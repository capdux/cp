// Complex expectation DSL (`is gt 5 and lt 10`, `is close to 4 precision 0.1`, `contains`, `len`, `empty`, `path`, `regex`).

const std = @import("std");
import { TestCaseCoreError, isAsciiAlnum } from "./utils.cp";

pub enum OrderingToken {
    Eq,
    Lt,
    Gt,
    Leq,
    Geq,

    pub fn displayName(): []const u8 {
        return switch (_) {
            .Eq => "eq",
            .Lt => "lt",
            .Gt => "gt",
            .Leq => "leq",
            .Geq => "geq",
        };
    }

    pub fn operatorStr(): []const u8 {
        return switch (_) {
            .Eq => "==",
            .Lt => "<",
            .Gt => ">",
            .Leq => "<=",
            .Geq => ">=",
        };
    }
}

pub enum PathToken {
    Any,
    Dir,
    File,

    pub fn displayName(): []const u8 {
        return switch (_) {
            .Any => "path",
            .Dir => "dir",
            .File => "file",
        };
    }
}

pub enum ComplexKind {
    Not,
    And,
    Or,
    Ord,
    AlmostEqual,
    Path,
    Contains,
    ContainsInOrder,
    Len,
    Count,
    Empty,
    Regex,
}

pub struct ComplexTestCase {
    pub kind: ComplexKind,
    pub ord_token: OrderingToken,
    pub path_token: PathToken,
    pub expected: []const u8,
    pub precision: []const u8,
    pub children: []ComplexTestCase,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.children.len) {
            _.children[i].deinit(allocator);
            i += 1;
        }
        if (_.children.len > 0) allocator.free(_.children);
    }

    pub static fn ord(tok: OrderingToken, expected: []const u8): ComplexTestCase {
        return .{
            .kind = .Ord,
            .ord_token = tok,
            .path_token = .Any,
            .expected = expected,
            .precision = "",
            .children = EMPTY_COMPLEX,
        };
    }

    pub static fn almostEqual(expected: []const u8, precision: []const u8): ComplexTestCase {
        return .{
            .kind = .AlmostEqual,
            .ord_token = .Eq,
            .path_token = .Any,
            .expected = expected,
            .precision = precision,
            .children = EMPTY_COMPLEX,
        };
    }

    pub static fn pathCheck(tok: PathToken): ComplexTestCase {
        return .{
            .kind = .Path,
            .ord_token = .Eq,
            .path_token = tok,
            .expected = "",
            .precision = "",
            .children = EMPTY_COMPLEX,
        };
    }

    pub static fn simpleUnary(kind: ComplexKind, expected: []const u8): ComplexTestCase {
        return .{
            .kind = kind,
            .ord_token = .Eq,
            .path_token = .Any,
            .expected = expected,
            .precision = "",
            .children = EMPTY_COMPLEX,
        };
    }

    /// Format the human-readable description used in generated test names.
    pub fn formatDisplay(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .Not => {
                const inner = try _.children[0].formatDisplay(allocator);
                defer allocator.free(inner);
                return std.fmt.allocPrint(allocator, "not {s}", .{inner});
            },
            .And => formatJoinedChildren(allocator, _.children, " and "),
            .Or => formatJoinedChildren(allocator, _.children, " or "),
            .Ord => std.fmt.allocPrint(allocator, "{s} {s}", .{ _.ord_token.displayName(), _.expected }),
            .AlmostEqual => std.fmt.allocPrint(allocator, "almost {s} p {s}", .{ _.expected, _.precision }),
            .Path => std.fmt.allocPrint(allocator, "path {s}", .{_.path_token.displayName()}),
            .Contains => std.fmt.allocPrint(allocator, "contains {s}", .{_.expected}),
            .ContainsInOrder => std.fmt.allocPrint(allocator, "contains in order {s}", .{_.expected}),
            .Len => std.fmt.allocPrint(allocator, "len {s}", .{_.expected}),
            .Count => std.fmt.allocPrint(allocator, "count {s}", .{_.expected}),
            .Empty => allocator.dupe(u8, "empty"),
            .Regex => std.fmt.allocPrint(allocator, "regex {s}", .{_.expected}),
        };
    }

    /// Generate the boolean expression checking `_result`.
    pub fn booleanCheck(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .Not => {
                const inner = try _.children[0].booleanCheck(allocator);
                defer allocator.free(inner);
                return std.fmt.allocPrint(allocator, "!({s})", .{inner});
            },
            .And => formatJoinedChecks(allocator, _.children, " && "),
            .Or => formatJoinedChecks(allocator, _.children, " || "),
            .Ord => std.fmt.allocPrint(allocator, "(_result {s} {s})", .{ _.ord_token.operatorStr(), _.expected }),
            .AlmostEqual => std.fmt.allocPrint(
                allocator,
                "((_result - ({s})).abs() < ({s}))",
                .{ _.expected, _.precision },
            ),
            .Path => switch (_.path_token) {
                .Any => allocator.dupe(u8, "::std::path::Path::new(&_result).exists()"),
                .Dir => allocator.dupe(u8, "::std::path::Path::new(&_result).is_dir()"),
                .File => allocator.dupe(u8, "::std::path::Path::new(&_result).is_file()"),
            },
            .Contains => std.fmt.allocPrint(
                allocator,
                "_result.into_iter().any(|x| x == {s})",
                .{_.expected},
            ),
            .ContainsInOrder => std.fmt.allocPrint(
                allocator,
                "_result.windows({s}.len()).any(|w| w == {s})",
                .{ _.expected, _.expected },
            ),
            .Len => std.fmt.allocPrint(allocator, "(_result.len() == {s})", .{_.expected}),
            .Count => std.fmt.allocPrint(allocator, "(_result.into_iter().count() == {s})", .{_.expected}),
            .Empty => allocator.dupe(u8, "_result.is_empty()"),
            .Regex => std.fmt.allocPrint(
                allocator,
                "::regex::Regex::new({s}).unwrap().is_match(&_result)",
                .{_.expected},
            ),
        };
    }

    /// Emit `assert!(<booleanCheck>)`.
    pub fn assertion(allocator: std.mem.Allocator): ![]u8 {
        const chk = try _.booleanCheck(allocator);
        defer allocator.free(chk);
        return std.fmt.allocPrint(allocator, "assert!({s})", .{chk});
    }
}

const EMPTY_COMPLEX_BACKING: [1]ComplexTestCase = .{.{
    .kind = .Empty,
    .ord_token = .Eq,
    .path_token = .Any,
    .expected = "",
    .precision = "",
    .children = undefined,
}};
const EMPTY_COMPLEX: []ComplexTestCase = EMPTY_COMPLEX_BACKING[0..0];

fn formatJoinedChildren(allocator: std.mem.Allocator, children: []const ComplexTestCase, sep: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < children.len) {
        if (i > 0) try out.appendSlice(allocator, sep);
        const s = try children[i].formatDisplay(allocator);
        defer allocator.free(s);
        try out.appendSlice(allocator, s);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

fn formatJoinedChecks(allocator: std.mem.Allocator, children: []const ComplexTestCase, sep: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '(');
    let i: usize = 0;
    while (i < children.len) {
        if (i > 0) try out.appendSlice(allocator, sep);
        const s = try children[i].booleanCheck(allocator);
        defer allocator.free(s);
        try out.appendSlice(allocator, s);
        i += 1;
    }
    try out.append(allocator, ')');
    return out.toOwnedSlice(allocator);
}

fn matchKeyword(s: []const u8, kw: []const u8): ([]const u8)? {
    if (!std.mem.startsWith(u8, s, kw)) return null;
    if (s.len > kw.len and (isAsciiAlnum(s[kw.len]) or s[kw.len] == '_')) return null;
    return std.mem.trimStart(u8, s[kw.len..], " \t\r\n");
}

fn findTopLevelConnector(s: []const u8, kw: []const u8): usize? {
    let depth: usize = 0;
    let i: usize = 0;
    while (i + kw.len <= s.len) {
        const c = s[i];
        if (c == '(' or c == '[') depth += 1;
        if ((c == ')' or c == ']') and depth > 0) depth -= 1;
        if (depth == 0 and std.mem.eql(u8, s[i .. i + kw.len], kw)) {
            const left_ok = i > 0 and (s[i - 1] == ' ' or s[i - 1] == '\t');
            const right_ok = (i + kw.len < s.len) and (s[i + kw.len] == ' ' or s[i + kw.len] == '\t');
            if (left_ok and right_ok) return i;
        }
        i += 1;
    }
    return null;
}

/// Parse a complex expectation DSL string (after `is` / `it`) into a `ComplexTestCase` tree.
pub fn parseComplexTestCase(allocator: std.mem.Allocator, raw: []const u8): !ComplexTestCase {
    const t = std.mem.trim(u8, raw, " \t\r\n");
    if (t.len == 0) return TestCaseCoreError.InvalidComplexExpr;

    // Strip outer parens `( ... )` when balanced
    if (t[0] == '(' and t[t.len - 1] == ')') {
        let depth: usize = 0;
        let wraps_all = true;
        let i: usize = 0;
        while (i < t.len) {
            if (t[i] == '(') depth += 1;
            if (t[i] == ')') depth -= 1;
            if (depth == 0 and i + 1 < t.len) {
                wraps_all = false;
                break;
            }
            i += 1;
        }
        if (wraps_all) return parseComplexTestCase(allocator, t[1 .. t.len - 1]);
    }

    // Split top-level `and` or `or`
    if (pos := findTopLevelConnector(t, "and")) {
        let parts: std.ArrayListUnmanaged(ComplexTestCase) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < parts.items.len) {
                parts.items[k].deinit(allocator);
                k += 1;
            }
            parts.deinit(allocator);
        }
        let cur = t;
        let p_opt: usize? = pos;
        while (p := p_opt) {
            try parts.append(allocator, try parseComplexTestCase(allocator, cur[0..p]));
            cur = std.mem.trim(u8, cur[p + 3 ..], " \t\r\n");
            p_opt = findTopLevelConnector(cur, "and");
        }
        try parts.append(allocator, try parseComplexTestCase(allocator, cur));
        return .{
            .kind = .And,
            .ord_token = .Eq,
            .path_token = .Any,
            .expected = "",
            .precision = "",
            .children = try parts.toOwnedSlice(allocator),
        };
    }

    if (pos := findTopLevelConnector(t, "or")) {
        let parts: std.ArrayListUnmanaged(ComplexTestCase) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < parts.items.len) {
                parts.items[k].deinit(allocator);
                k += 1;
            }
            parts.deinit(allocator);
        }
        let cur = t;
        let p_opt: usize? = pos;
        while (p := p_opt) {
            try parts.append(allocator, try parseComplexTestCase(allocator, cur[0..p]));
            cur = std.mem.trim(u8, cur[p + 2 ..], " \t\r\n");
            p_opt = findTopLevelConnector(cur, "or");
        }
        try parts.append(allocator, try parseComplexTestCase(allocator, cur));
        return .{
            .kind = .Or,
            .ord_token = .Eq,
            .path_token = .Any,
            .expected = "",
            .precision = "",
            .children = try parts.toOwnedSlice(allocator),
        };
    }

    if (rest := matchKeyword(t, "not")) {
        let child = try allocator.alloc(ComplexTestCase, 1);
        errdefer allocator.free(child);
        child[0] = try parseComplexTestCase(allocator, rest);
        return .{
            .kind = .Not,
            .ord_token = .Eq,
            .path_token = .Any,
            .expected = "",
            .precision = "",
            .children = child,
        };
    }

    if (rest := matchKeyword(t, "equal_to")) return ComplexTestCase.ord(.Eq, rest);
    if (rest := matchKeyword(t, "eq")) return ComplexTestCase.ord(.Eq, rest);
    if (rest := matchKeyword(t, "less_or_equal_than")) return ComplexTestCase.ord(.Leq, rest);
    if (rest := matchKeyword(t, "leq")) return ComplexTestCase.ord(.Leq, rest);
    if (rest := matchKeyword(t, "greater_or_equal_than")) return ComplexTestCase.ord(.Geq, rest);
    if (rest := matchKeyword(t, "geq")) return ComplexTestCase.ord(.Geq, rest);
    if (rest := matchKeyword(t, "less_than")) return ComplexTestCase.ord(.Lt, rest);
    if (rest := matchKeyword(t, "lt")) return ComplexTestCase.ord(.Lt, rest);
    if (rest := matchKeyword(t, "greater_than")) return ComplexTestCase.ord(.Gt, rest);
    if (rest := matchKeyword(t, "gt")) return ComplexTestCase.ord(.Gt, rest);

    if (rest := matchKeyword(t, "almost_equal_to")) {
        const ppos = std.mem.indexOf(u8, rest, "precision") orelse return TestCaseCoreError.InvalidComplexExpr;
        return ComplexTestCase.almostEqual(
            std.mem.trim(u8, rest[0..ppos], " \t\r\n"),
            std.mem.trim(u8, rest[ppos + 9 ..], " \t\r\n"),
        );
    }
    if (rest := matchKeyword(t, "almost")) {
        const ppos = std.mem.indexOf(u8, rest, "precision") orelse return TestCaseCoreError.InvalidComplexExpr;
        return ComplexTestCase.almostEqual(
            std.mem.trim(u8, rest[0..ppos], " \t\r\n"),
            std.mem.trim(u8, rest[ppos + 9 ..], " \t\r\n"),
        );
    }

    if (matchKeyword(t, "existing_path") != null) return ComplexTestCase.pathCheck(.Any);
    if (matchKeyword(t, "directory") != null or matchKeyword(t, "dir") != null) return ComplexTestCase.pathCheck(.Dir);
    if (matchKeyword(t, "file") != null) return ComplexTestCase.pathCheck(.File);
    if (rest := matchKeyword(t, "contains_in_order")) return ComplexTestCase.simpleUnary(.ContainsInOrder, rest);
    if (rest := matchKeyword(t, "contains")) return ComplexTestCase.simpleUnary(.Contains, rest);
    if (rest := matchKeyword(t, "has_length")) return ComplexTestCase.simpleUnary(.Len, rest);
    if (rest := matchKeyword(t, "len")) return ComplexTestCase.simpleUnary(.Len, rest);
    if (rest := matchKeyword(t, "has_count")) return ComplexTestCase.simpleUnary(.Count, rest);
    if (rest := matchKeyword(t, "count")) return ComplexTestCase.simpleUnary(.Count, rest);
    if (matchKeyword(t, "empty") != null) return ComplexTestCase.simpleUnary(.Empty, "");
    if (rest := matchKeyword(t, "matching_regex")) return ComplexTestCase.simpleUnary(.Regex, rest);
    if (rest := matchKeyword(t, "matches_regex")) return ComplexTestCase.simpleUnary(.Regex, rest);

    return TestCaseCoreError.InvalidComplexExpr;
}
