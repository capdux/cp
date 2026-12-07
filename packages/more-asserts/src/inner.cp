// Internal cold panic/error formatting helpers (mirrors crates.io/more-asserts inner.rs).

const std = @import("std");
const builtin = @import("builtin");

/// Comparison operator kinds used in assertion diagnostics.
pub enum AssertOp {
    Gt,
    Ge,
    Lt,
    Le,
    Eq,
    Ne,
    InRange,
    Near,
    Contains,
    StartsWith,
    EndsWith,
    Unreachable,

    pub fn symbol(): []const u8 {
        return switch (_) {
            .Gt => ">",
            .Ge => ">=",
            .Lt => "<",
            .Le => "<=",
            .Eq => "==",
            .Ne => "!=",
            .InRange => "in",
            .Near => "~=",
            .Contains => "contains",
            .StartsWith => "starts_with",
            .EndsWith => "ends_with",
            .Unreachable => "unreachable",
        };
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .Gt => "assert_gt",
            .Ge => "assert_ge",
            .Lt => "assert_lt",
            .Le => "assert_le",
            .Eq => "assert_eq",
            .Ne => "assert_ne",
            .InRange => "assert_in_range",
            .Near => "assert_near",
            .Contains => "assert_contains",
            .StartsWith => "assert_starts_with",
            .EndsWith => "assert_ends_with",
            .Unreachable => "assert_unreachable",
        };
    }
}

/// Return true when compiled in Debug mode (for `debugAssert*` helpers).
pub fn isDebugBuild(): bool {
    return builtin.mode == .debug;
}

/// Cold panic helper for failed binary comparison assertions.
pub fn failComparison(comptime T: type, op: AssertOp, left: T, right: T, msg: ([]const u8)?): noreturn {
    @branchHint(.cold);
    if (m := msg) {
        std.debug.panic(
            "assertion failed: `(left {s} right)`\n  left: `{any}`\n right: `{any}`: {s}",
            .{ op.symbol(), left, right, m },
        );
    }
    std.debug.panic(
        "assertion failed: `(left {s} right)`\n  left: `{any}`\n right: `{any}`",
        .{ op.symbol(), left, right },
    );
}

/// Cold panic helper for unreachable assertions.
pub fn failUnreachable(msg: ([]const u8)?): noreturn {
    @branchHint(.cold);
    if (m := msg) {
        std.debug.panic("assertion failed: entered unreachable code: {s}", .{m});
    }
    std.debug.panic("assertion failed: entered unreachable code", .{});
}
