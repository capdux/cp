// `TestCase` parser and Rust `#[test]` function renderer mirroring `test-case-core/src/test_case.rs`.

const std = @import("std");
import { TestCaseComment, TestCaseCoreError, escapeTestName } from "./utils.cp";
import { TestCaseExpression } from "./expr.cp";

pub struct TestFnInfo {
    pub ident: []const u8,
    pub is_async: bool,
    pub return_type: []const u8,
    pub extra_attrs: []const []const u8,
}

/// Split top-level comma-separated argument expressions (respecting `()`, `[]`, `{}`, strings).
pub fn splitTopLevelArgs(allocator: std.mem.Allocator, raw: []const u8): ![][]const u8 {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(allocator);

    let depth_p: usize = 0;
    let depth_b: usize = 0;
    let depth_c: usize = 0;
    let in_str = false;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= raw.len) {
        if (i < raw.len) {
            const c = raw[i];
            if (in_str) {
                if (c == '\\' and i + 1 < raw.len) {
                    i += 2;
                    continue;
                }
                if (c == '"') in_str = false;
                i += 1;
                continue;
            }
            if (c == '"') {
                in_str = true;
                i += 1;
                continue;
            }
            if (c == '(') depth_p += 1;
            if (c == ')' and depth_p > 0) depth_p -= 1;
            if (c == '[') depth_b += 1;
            if (c == ']' and depth_b > 0) depth_b -= 1;
            if (c == '{') depth_c += 1;
            if (c == '}' and depth_c > 0) depth_c -= 1;
        }
        if ((i == raw.len or raw[i] == ',') and depth_p == 0 and depth_b == 0 and depth_c == 0) {
            const seg = std.mem.trim(u8, raw[start..i], " \t\r\n");
            if (seg.len > 0) try out.append(allocator, seg);
            start = i + 1;
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

fn findTopLevelToken(src: []const u8, needle: []const u8): usize? {
    let depth_p: usize = 0;
    let depth_b: usize = 0;
    let depth_c: usize = 0;
    let in_str = false;
    let i: usize = 0;
    while (i + needle.len <= src.len) {
        const c = src[i];
        if (in_str) {
            if (c == '\\' and i + 1 < src.len) {
                i += 2;
                continue;
            }
            if (c == '"') in_str = false;
            i += 1;
            continue;
        }
        if (c == '"') {
            in_str = true;
            i += 1;
            continue;
        }
        if (c == '(') depth_p += 1;
        if (c == ')' and depth_p > 0) depth_p -= 1;
        if (c == '[') depth_b += 1;
        if (c == ']' and depth_b > 0) depth_b -= 1;
        if (c == '{') depth_c += 1;
        if (c == '}' and depth_c > 0) depth_c -= 1;
        if (depth_p == 0 and depth_b == 0 and depth_c == 0 and std.mem.eql(u8, src[i .. i + needle.len], needle)) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Parsed single `#[test_case(args... => expr ; "comment")]` invocation.
pub struct TestCase {
    pub args: [][]const u8,
    pub expression: TestCaseExpression?,
    pub name: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.args.len > 0) allocator.free(_.args);
        if (_.expression != null) _.expression.?.deinit(allocator);
        allocator.free(_.name);
    }

    pub static fn buildName(
        allocator: std.mem.Allocator,
        args: []const []const u8,
        expr_opt: TestCaseExpression?,
        comment_opt: TestCaseComment?,
        prefix_opt: ([]const u8)?,
    ): ![]u8 {
        if (c := comment_opt) {
            if (prefix_opt == null) {
                return escapeTestName(allocator, c.comment);
            }
        }
        let acc: std.ArrayListUnmanaged(u8) = .empty;
        defer acc.deinit(allocator);
        if (p := prefix_opt) {
            try acc.appendSlice(allocator, p);
            try acc.append(allocator, '_');
        }
        let i: usize = 0;
        while (i < args.len) {
            try acc.appendSlice(allocator, args[i]);
            try acc.append(allocator, '_');
            i += 1;
        }
        try acc.appendSlice(allocator, "expects");
        if (e := expr_opt) {
            const ed = try e.formatDisplay(allocator);
            defer allocator.free(ed);
            try acc.append(allocator, ' ');
            try acc.appendSlice(allocator, ed);
        }
        return escapeTestName(allocator, acc.items);
    }

    /// Parse `arg1, arg2 [=> expected] [; "description"]`.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): !TestCase {
        let main_part = std.mem.trim(u8, raw, " \t\r\n");
        let comment_opt: TestCaseComment? = null;
        if (semi := findTopLevelToken(main_part, ";")) {
            comment_opt = try TestCaseComment.parse(main_part[semi..]);
            main_part = std.mem.trim(u8, main_part[0..semi], " \t\r\n");
        }

        let expr_opt: TestCaseExpression? = null;
        errdefer if (expr_opt != null) expr_opt.?.deinit(allocator);
        if (arrow := findTopLevelToken(main_part, "=>")) {
            expr_opt = try TestCaseExpression.parse(allocator, main_part[arrow..]);
            main_part = std.mem.trim(u8, main_part[0..arrow], " \t\r\n");
        }

        const args = try splitTopLevelArgs(allocator, main_part);
        errdefer allocator.free(args);
        if (args.len == 0) return TestCaseCoreError.EmptyArgs;

        const name = try TestCase.buildName(allocator, args, expr_opt, comment_opt, null);
        return .{ .args = args, .expression = expr_opt, .name = name };
    }

    /// Render the generated Rust test function for `fn_info` at index `test_number`.
    pub fn render(allocator: std.mem.Allocator, fn_info: TestFnInfo, test_number: usize): ![]u8 {
        const sep = if (_.name.len > 0 and _.name[0] == '_') "" else "_";
        const full_name = try std.fmt.allocPrint(allocator, "test_case_{d}{s}{s}", .{ test_number, sep, _.name });
        defer allocator.free(full_name);

        let attrs_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer attrs_buf.deinit(allocator);
        if (!fn_info.is_async) {
            try attrs_buf.appendSlice(allocator, "#[::core::prelude::v1::test]\n");
        }
        if (e := _.expression) {
            const e_attrs = try e.attributes(allocator);
            defer {
                let k: usize = 0;
                while (k < e_attrs.len) {
                    allocator.free(e_attrs[k]);
                    k += 1;
                }
                allocator.free(e_attrs);
            }
            let k: usize = 0;
            while (k < e_attrs.len) {
                try attrs_buf.appendSlice(allocator, e_attrs[k]);
                try attrs_buf.append(allocator, '\n');
                k += 1;
            }
        }
        try attrs_buf.appendSlice(allocator, "#[allow(clippy::bool_assert_comparison)]\n");
        try attrs_buf.appendSlice(allocator, "#[allow(unknown_lints, clippy::redundant_test_prefix)]\n");
        let ai: usize = 0;
        while (ai < fn_info.extra_attrs.len) {
            try attrs_buf.appendSlice(allocator, "#[");
            try attrs_buf.appendSlice(allocator, fn_info.extra_attrs[ai]);
            try attrs_buf.appendSlice(allocator, "]\n");
            ai += 1;
        }

        let args_joined: std.ArrayListUnmanaged(u8) = .empty;
        defer args_joined.deinit(allocator);
        let i: usize = 0;
        while (i < _.args.len) {
            if (i > 0) try args_joined.appendSlice(allocator, ", ");
            try args_joined.appendSlice(allocator, _.args[i]);
            i += 1;
        }

        const async_kw = if (fn_info.is_async) "async " else "";
        const await_sfx = if (fn_info.is_async) ".await" else "";
        const call_line = try std.fmt.allocPrint(
            allocator,
            "    let _result = super::{s}({s}){s};",
            .{ fn_info.ident, args_joined.items, await_sfx },
        );
        defer allocator.free(call_line);

        let ret_sig: []u8 = undefined;
        let expected_line: []u8 = undefined;
        if (e := _.expression) {
            ret_sig = try allocator.dupe(u8, "");
            errdefer allocator.free(ret_sig);
            expected_line = try e.assertion(allocator);
        } else {
            ret_sig = if (fn_info.return_type.len > 0)
                try std.fmt.allocPrint(allocator, " -> {s}", .{fn_info.return_type})
            else
                try allocator.dupe(u8, "");
            errdefer allocator.free(ret_sig);
            expected_line = try allocator.dupe(u8, "_result");
        }
        defer allocator.free(ret_sig);
        defer allocator.free(expected_line);

        return std.fmt.allocPrint(
            allocator,
            "{s}{s}fn {s}(){s} {{\n{s}\n    {s}\n}}",
            .{ attrs_buf.items, async_kw, full_name, ret_sig, call_line, expected_line },
        );
    }
}
