// `TestCaseExpression` and `TestCaseResult` mirroring `test-case-core/src/expr.rs`.

const std = @import("std");
import {
    Modifier,
    TestCaseCoreError,
    isAsciiAlnum,
    parseLeadingModifiers,
} from "./utils.cp";
import { ComplexTestCase, parseComplexTestCase } from "./complex_expr.cp";

pub enum TestCaseResultKind {
    Empty,
    Simple,
    Matching,
    Panicking,
    With,
    UseFn,
    Complex,
}

pub struct TestCaseExpression {
    pub modifiers: []Modifier,
    pub kind: TestCaseResultKind,
    /// Primary expression / pattern / function path / panic message.
    pub expr: []const u8,
    /// Optional `if <guard>` for `Matching`.
    pub guard: ([]const u8)?,
    /// Optional parsed `ComplexTestCase` when `kind == .Complex`.
    pub complex: ComplexTestCase?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.modifiers.len > 0) allocator.free(_.modifiers);
        if (_.complex != null) _.complex.?.deinit(allocator);
    }

    /// Parse `=> [modifiers] <result-spec>` into a `TestCaseExpression`.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): !TestCaseExpression {
        const t = std.mem.trim(u8, raw, " \t\r\n");
        if (!std.mem.startsWith(u8, t, "=>")) return TestCaseCoreError.MissingFatArrow;
        let pm = try parseLeadingModifiers(allocator, t[2..]);
        errdefer pm.deinit(allocator);
        const body = std.mem.trim(u8, pm.rest, " \t\r\n");

        if (body.len == 0) {
            if (pm.modifiers.len == 0) return TestCaseCoreError.InvalidExpression;
            return .{
                .modifiers = pm.modifiers,
                .kind = .Empty,
                .expr = "",
                .guard = null,
                .complex = null,
            };
        }

        if (std.mem.startsWith(u8, body, "matches") and (body.len == 7 or !isAsciiAlnum(body[7]))) {
            const rest = std.mem.trim(u8, body[7..], " \t\r\n");
            if (rest.len == 0) return TestCaseCoreError.InvalidExpression;
            if (if_pos := std.mem.indexOf(u8, rest, " if ")) {
                return .{
                    .modifiers = pm.modifiers,
                    .kind = .Matching,
                    .expr = std.mem.trim(u8, rest[0..if_pos], " \t\r\n"),
                    .guard = std.mem.trim(u8, rest[if_pos + 4 ..], " \t\r\n"),
                    .complex = null,
                };
            }
            return .{
                .modifiers = pm.modifiers,
                .kind = .Matching,
                .expr = rest,
                .guard = null,
                .complex = null,
            };
        }

        if ((std.mem.startsWith(u8, body, "is") and body.len > 2 and !isAsciiAlnum(body[2])) or
            (std.mem.startsWith(u8, body, "it") and body.len > 2 and !isAsciiAlnum(body[2])))
        {
            const rest = std.mem.trim(u8, body[2..], " \t\r\n");
            const c = try parseComplexTestCase(allocator, rest);
            return .{
                .modifiers = pm.modifiers,
                .kind = .Complex,
                .expr = rest,
                .guard = null,
                .complex = c,
            };
        }

        if (std.mem.startsWith(u8, body, "using") and (body.len == 5 or !isAsciiAlnum(body[5]))) {
            const rest = std.mem.trim(u8, body[5..], " \t\r\n");
            if (rest.len == 0) return TestCaseCoreError.InvalidExpression;
            return .{
                .modifiers = pm.modifiers,
                .kind = .UseFn,
                .expr = rest,
                .guard = null,
                .complex = null,
            };
        }

        if (std.mem.startsWith(u8, body, "with") and (body.len == 4 or !isAsciiAlnum(body[4]))) {
            const rest = std.mem.trim(u8, body[4..], " \t\r\n");
            if (rest.len == 0) return TestCaseCoreError.InvalidExpression;
            return .{
                .modifiers = pm.modifiers,
                .kind = .With,
                .expr = rest,
                .guard = null,
                .complex = null,
            };
        }

        if (std.mem.startsWith(u8, body, "panics") and (body.len == 6 or !isAsciiAlnum(body[6]))) {
            const rest = std.mem.trim(u8, body[6..], " \t\r\n");
            if (rest.len > 0) {
                const last = rest[rest.len - 1];
                if (last == '+' or last == '-' or last == '*' or last == '/') {
                    return TestCaseCoreError.MalformedPanicMessage;
                }
            }
            return .{
                .modifiers = pm.modifiers,
                .kind = .Panicking,
                .expr = rest,
                .guard = null,
                .complex = null,
            };
        }

        return .{
            .modifiers = pm.modifiers,
            .kind = .Simple,
            .expr = body,
            .guard = null,
            .complex = null,
        };
    }

    /// Format expectation summary for test name generation.
    pub fn formatDisplay(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.modifiers.len) {
            try out.appendSlice(allocator, "inconclusive");
            i += 1;
        }
        const suffix = switch (_.kind) {
            .Empty => try allocator.dupe(u8, "empty"),
            .Simple => try allocator.dupe(u8, _.expr),
            .Matching => if (g := _.guard)
                try std.fmt.allocPrint(allocator, "matching {s} {s}", .{ _.expr, g })
            else
                try std.fmt.allocPrint(allocator, "matching {s}", .{_.expr}),
            .Panicking => if (_.expr.len > 0)
                try std.fmt.allocPrint(allocator, "panicking Some({s})", .{_.expr})
            else
                try allocator.dupe(u8, "panicking None"),
            .With => try std.fmt.allocPrint(allocator, "with {s}", .{_.expr}),
            .UseFn => try std.fmt.allocPrint(allocator, "use {s}", .{_.expr}),
            .Complex => blk: {
                const d = try _.complex.?.formatDisplay(allocator);
                defer allocator.free(d);
                break :blk try std.fmt.allocPrint(allocator, "complex {s}", .{d});
            },
        };
        defer allocator.free(suffix);
        try out.appendSlice(allocator, suffix);
        return out.toOwnedSlice(allocator);
    }

    /// Generate assertion statement(s) operating on `_result`.
    pub fn assertion(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .Simple => std.fmt.allocPrint(allocator, "assert_eq!(_result, {s})", .{_.expr}),
            .Matching => if (g := _.guard)
                std.fmt.allocPrint(
                    allocator,
                    "match _result {{ {s} if {s} => (), e => panic!(\"Expected `{s} if {s}` found {{:?}}\", e) }}",
                    .{ _.expr, g, _.expr, g },
                )
            else
                std.fmt.allocPrint(
                    allocator,
                    "match _result {{ {s} => (), e => panic!(\"Expected `{s}` found {{:?}}\", e) }}",
                    .{ _.expr, _.expr },
                ),
            .Panicking, .Empty => allocator.dupe(u8, ""),
            .With => std.fmt.allocPrint(allocator, "let fun = {s}; fun(_result)", .{_.expr}),
            .UseFn => std.fmt.allocPrint(allocator, "{s}(_result)", .{_.expr}),
            .Complex => _.complex.?.assertion(allocator),
        };
    }

    /// Collect generated attributes (`#[ignore...]`, `#[should_panic...]`).
    pub fn attributes(allocator: std.mem.Allocator): ![][]u8 {
        let out: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) {
                allocator.free(out.items[k]);
                k += 1;
            }
            out.deinit(allocator);
        }
        let i: usize = 0;
        while (i < _.modifiers.len) {
            try out.append(allocator, try _.modifiers[i].formatAttribute(allocator));
            i += 1;
        }
        if (_.kind == .Panicking) {
            if (_.expr.len > 0) {
                try out.append(allocator, try std.fmt.allocPrint(allocator, "#[should_panic(expected = {s})]", .{_.expr}));
            } else {
                try out.append(allocator, try allocator.dupe(u8, "#[should_panic]"));
            }
        }
        return out.toOwnedSlice(allocator);
    }
}
