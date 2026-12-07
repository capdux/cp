// Source: crates.io/assert_matches@1.5.0 (https://github.com/murarth/assert_matches, MIT/Apache-2.0) | Upstream LOC: 146 -> CP LOC: 151 (103.4%)
// Provides pattern-matching assertions analogous to Rust's `assert_matches!` and `debug_assert_matches!`.

const std = @import("std");

/// Error returned by non-panicking `checkMatches*` helpers when a value does not match.
pub const AssertMatchesError = error {
    AssertionFailed,
};

/// Returns true when debug assertions are active (Debug / ReleaseSafe builds).
pub fn debugAssertionsEnabled(): bool {
    return std.debug.runtime_safety;
}

/// Formats a mismatch diagnostic into `buf`, returning the written slice.
/// Matches Rust's `assertion failed: \`{:?}\` does not match \`{}\`` format.
pub fn formatMismatch(
    buf: []u8,
    actual_repr: []const u8,
    pattern_repr: []const u8,
    custom_msg: ([]const u8)?,
): []const u8 {
    if (msg := custom_msg) {
        return std.fmt.bufPrint(
            buf,
            "assertion failed: `{s}` does not match `{s}`: {s}",
            .{ actual_repr, pattern_repr, msg },
        ) catch buf[0..0];
    }
    return std.fmt.bufPrint(
        buf,
        "assertion failed: `{s}` does not match `{s}`",
        .{ actual_repr, pattern_repr },
    ) catch buf[0..0];
}

/// Checks whether a boolean match condition holds, returning `AssertMatchesError.AssertionFailed` otherwise.
pub fn checkMatches(matched: bool): !void {
    if (!matched) {
        return AssertMatchesError.AssertionFailed;
    }
}

/// Checks whether `matched` and `guard` both hold.
pub fn checkMatchesGuard(matched: bool, guard: bool): !void {
    if (!matched || !guard) {
        return AssertMatchesError.AssertionFailed;
    }
}

/// Asserts that a pattern match succeeded; panics with a formatted diagnostic on failure.
pub fn assertMatches(matched: bool, actual_repr: []const u8, pattern_repr: []const u8) {
    if (!matched) {
        std.debug.panic("assertion failed: `{s}` does not match `{s}`", .{ actual_repr, pattern_repr });
    }
}

/// Asserts that a pattern match succeeded with an additional custom message.
pub fn assertMatchesMsg(
    matched: bool,
    actual_repr: []const u8,
    pattern_repr: []const u8,
    custom_msg: []const u8,
) {
    if (!matched) {
        std.debug.panic(
            "assertion failed: `{s}` does not match `{s}`: {s}",
            .{ actual_repr, pattern_repr, custom_msg },
        );
    }
}

/// Asserts that a pattern match AND a guard expression both succeeded.
pub fn assertMatchesGuard(
    matched: bool,
    guard: bool,
    actual_repr: []const u8,
    pattern_repr: []const u8,
    guard_repr: []const u8,
) {
    if (!matched || !guard) {
        std.debug.panic(
            "assertion failed: `{s}` does not match `{s} if {s}`",
            .{ actual_repr, pattern_repr, guard_repr },
        );
    }
}

/// Asserts that a pattern match AND guard succeeded, with a custom message.
pub fn assertMatchesGuardMsg(
    matched: bool,
    guard: bool,
    actual_repr: []const u8,
    pattern_repr: []const u8,
    guard_repr: []const u8,
    custom_msg: []const u8,
) {
    if (!matched || !guard) {
        std.debug.panic(
            "assertion failed: `{s}` does not match `{s} if {s}`: {s}",
            .{ actual_repr, pattern_repr, guard_repr, custom_msg },
        );
    }
}

/// Asserts that a tagged union or enum value matches the expected tag.
pub fn assertMatchesTag<T, E>(value: T, expected_tag: E) {
    const active = std.meta.activeTag(value);
    if (!std.mem.eql(u8, @tagName(active), @tagName(expected_tag))) {
        std.debug.panic(
            "assertion failed: `{s}` does not match `{s}`",
            .{ @tagName(active), @tagName(expected_tag) },
        );
    }
}

/// Non-panicking check that a tagged union or enum value matches the expected tag.
pub fn checkMatchesTag<T, E>(value: T, expected_tag: E): !void {
    if (!std.mem.eql(u8, @tagName(std.meta.activeTag(value)), @tagName(expected_tag))) {
        return AssertMatchesError.AssertionFailed;
    }
}

/// Non-panicking check that a tagged union or enum value matches any tag in `expected_tags`.
pub fn checkMatchesAnyTag<T, S>(value: T, expected_tags: S): !void {
    const active_name = @tagName(std.meta.activeTag(value));
    for (tag of expected_tags) {
        if (std.mem.eql(u8, active_name, @tagName(tag))) return;
    }
    return AssertMatchesError.AssertionFailed;
}

/// Debug-only counterpart of `assertMatches` (active only in Debug / ReleaseSafe builds).
pub fn debugAssertMatches(matched: bool, actual_repr: []const u8, pattern_repr: []const u8) {
    if (debugAssertionsEnabled()) {
        assertMatches(matched, actual_repr, pattern_repr);
    }
}

/// Debug-only counterpart of `assertMatchesMsg`.
pub fn debugAssertMatchesMsg(
    matched: bool,
    actual_repr: []const u8,
    pattern_repr: []const u8,
    custom_msg: []const u8,
) {
    if (debugAssertionsEnabled()) {
        assertMatchesMsg(matched, actual_repr, pattern_repr, custom_msg);
    }
}
