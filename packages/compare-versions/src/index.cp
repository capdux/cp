// Source: npm/compare-versions@6.1.1 (https://github.com/omichelsen/compare-versions, MIT) | Upstream LOC: 245 -> CP LOC: 523 (213.5%)

const std = @import("std");

/// Errors returned by `compare-versions` validation, parsing, and comparison functions.
pub const CompareError = error{
    InvalidSemver,
    InvalidOperator,
    OutOfMemory,
};

/// Parse an operator string (`">"`, `">="`, `"="`, `"<"`, `"<="`, `"!="`) into a `CompareOperator`.
pub fn parseCompareOperator(op: []const u8) -> !CompareOperator {
    if (std.mem.eql(u8, op, ">")) return CompareOperator.Gt;
    if (std.mem.eql(u8, op, ">=")) return CompareOperator.Gte;
    if (std.mem.eql(u8, op, "=")) return CompareOperator.Eq;
    if (std.mem.eql(u8, op, "<")) return CompareOperator.Lt;
    if (std.mem.eql(u8, op, "<=")) return CompareOperator.Lte;
    if (std.mem.eql(u8, op, "!=")) return CompareOperator.Neq;
    return CompareError.InvalidOperator;
}

/// Allowed arithmetic comparison operators (mirrors `CompareOperator` in `src/utils.ts`).
pub enum CompareOperator {
    Gt,
    Gte,
    Eq,
    Lt,
    Lte,
    Neq,

    /// Parse an operator string (`">"`, `">="`, `"="`, `"<"`, `"<="`, `"!="`) into a `CompareOperator`.
    pub static fn fromString(op: []const u8) -> !CompareOperator {
        return parseCompareOperator(op);
    }

    /// Return the canonical string representation of this operator.
    pub fn toString() -> []const u8 {
        return switch (_) {
            .Gt => ">",
            .Gte => ">=",
            .Eq => "=",
            .Lt => "<",
            .Lte => "<=",
            .Neq => "!=",
        };
    }

    /// Check whether a comparison result (`-1`, `0`, or `1`) satisfies this operator.
    pub fn matches(res: i8) -> bool {
        return switch (_) {
            .Gt => res == 1,
            .Gte => res == 0 or res == 1,
            .Eq => res == 0,
            .Lte => res == -1 or res == 0,
            .Lt => res == -1,
            .Neq => res == -1 or res == 1,
        };
    }
}

/// Allowed operator strings (mirrors `allowedOperators` in `src/compare.ts`).
pub const ALLOWED_OPERATORS: [6][]const u8 = [">", ">=", "=", "<=", "<", "!="];

/// Parsed semver capture groups mirroring `validateAndParse` in `src/utils.ts`.
/// Corresponds to the 5 regex capture groups:
/// `[major, minor, patch, fourth, prerelease]`.
pub struct ParsedSemver {
    pub major: []const u8,
    pub minor: ([]const u8)?,
    pub patch: ([]const u8)?,
    pub fourth: ([]const u8)?,
    pub prerelease: ([]const u8)?,
}

fn isAsciiDigit(c: u8) -> bool {
    return c >= '0' and c <= '9';
}

fn isAsciiAlpha(c: u8) -> bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z');
}

fn isIdentChar(c: u8) -> bool {
    return isAsciiDigit(c) or isAsciiAlpha(c) or c == '-';
}

fn isPrefixChar(c: u8) -> bool {
    return c == 'v' or c == 'V' or c == '^' or c == '~' or c == '<' or c == '>' or c == '=';
}

fn isWildcardChar(c: u8) -> bool {
    return c == 'x' or c == 'X' or c == '*';
}

fn isWildcard(s: []const u8) -> bool {
    return s.len == 1 and isWildcardChar(s[0]);
}

/// Parse a dotted sequence of `[\da-zA-Z\-]+` identifiers starting at `pos`.
/// Returns the end position if at least one valid identifier is matched, else null.
fn parseIdentList(s: []const u8, start: usize) -> usize? {
    if (start >= s.len or !isIdentChar(s[start])) return null;
    let i: usize = start;
    while (i < s.len) {
        if (!isIdentChar(s[i])) break;
        while (i < s.len and isIdentChar(s[i])) {
            i += 1;
        }
        if (i < s.len and s[i] == '.') {
            if (i + 1 >= s.len or !isIdentChar(s[i + 1])) return null;
            i += 1;
        } else {
            break;
        }
    }
    return i;
}

/// Parse a numeric or wildcard segment (`[x*]|\d+`) starting at `start`.
fn parseNumOrWildcard(s: []const u8, start: usize) -> usize? {
    if (start >= s.len) return null;
    if (isWildcardChar(s[start])) {
        return start + 1;
    }
    if (!isAsciiDigit(s[start])) return null;
    let i: usize = start;
    while (i < s.len and isAsciiDigit(s[i])) {
        i += 1;
    }
    return i;
}

/// Match the `semver` regex from `src/utils.ts`:
/// `/^[v^~<>=]*?(\d+)(?:\.([x*]|\d+)(?:\.([x*]|\d+)(?:\.([x*]|\d+))?(?:-([\da-z\-]+(?:\.[\da-z\-]+)*))?(?:\+[\da-z\-]+(?:\.[\da-z\-]+)*)?)?)?$/i`
fn matchSemver(version: []const u8) -> ParsedSemver? {
    let i: usize = 0;
    while (i < version.len and isPrefixChar(version[i])) {
        i += 1;
    }
    if (i >= version.len or !isAsciiDigit(version[i])) return null;
    const major_start = i;
    while (i < version.len and isAsciiDigit(version[i])) {
        i += 1;
    }
    const major = version[major_start..i];
    let minor: ([]const u8)? = null;
    let patch: ([]const u8)? = null;
    let fourth: ([]const u8)? = null;
    let prerelease: ([]const u8)? = null;

    if (i < version.len) {
        if (version[i] != '.') return null;
        i += 1;
        const minor_end = parseNumOrWildcard(version, i) orelse return null;
        minor = version[i..minor_end];
        i = minor_end;

        if (i < version.len) {
            if (version[i] != '.') return null;
            i += 1;
            const patch_end = parseNumOrWildcard(version, i) orelse return null;
            patch = version[i..patch_end];
            i = patch_end;

            // Optional 4th numeric/wildcard segment
            if (i < version.len and version[i] == '.') {
                i += 1;
                const fourth_end = parseNumOrWildcard(version, i) orelse return null;
                fourth = version[i..fourth_end];
                i = fourth_end;
            }

            // Optional pre-release
            if (i < version.len and version[i] == '-') {
                i += 1;
                const pre_end = parseIdentList(version, i) orelse return null;
                prerelease = version[i..pre_end];
                i = pre_end;
            }

            // Optional build metadata
            if (i < version.len and version[i] == '+') {
                i += 1;
                const build_end = parseIdentList(version, i) orelse return null;
                i = build_end;
            }
        }
    }

    if (i != version.len) return null;
    return ParsedSemver{
        .major = major,
        .minor = minor,
        .patch = patch,
        .fourth = fourth,
        .prerelease = prerelease,
    };
}

/// Validate and parse a semver string into its capture groups (mirrors `validateAndParse` in `src/utils.ts`).
pub fn validateAndParse(version: []const u8) -> !ParsedSemver {
    if (parsed := matchSemver(version)) {
        return parsed;
    }
    return CompareError.InvalidSemver;
}

/// Parse leading base-10 integer digits mirroring JS `parseInt(v, 10)`.
/// Returns `null` if no leading digits are present (`isNaN(n)`).
fn tryParseJsInt(v: []const u8) -> i64? {
    let i: usize = 0;
    while (i < v.len and (v[i] == ' ' or v[i] == '\t' or v[i] == '\n' or v[i] == '\r')) {
        i += 1;
    }
    if (i >= v.len) return null;
    let neg = false;
    if (v[i] == '-') {
        neg = true;
        i += 1;
    } else if (v[i] == '+') {
        i += 1;
    }
    if (i >= v.len or !isAsciiDigit(v[i])) return null;
    let acc: i64 = 0;
    while (i < v.len and isAsciiDigit(v[i])) {
        const d: i64 = @as(i64, @intCast(v[i] - '0'));
        acc = acc * 10 + d;
        i += 1;
    }
    return if (neg) -acc else acc;
}

fn compareLex(a: []const u8, b: []const u8) -> i8 {
    const order = std.mem.order(u8, a, b);
    return switch (order) {
        .lt => -1,
        .eq => 0,
        .gt => 1,
    };
}

fn compareStrings(a: []const u8, b: []const u8) -> i8 {
    if (isWildcard(a) or isWildcard(b)) return 0;
    const ap = tryParseJsInt(a);
    const bp = tryParseJsInt(b);
    if (av := ap) {
        if (bv := bp) {
            if (av > bv) return 1;
            if (av < bv) return -1;
            return 0;
        }
    }
    // forceType: if one parsed as number and one stayed string, stringify the number and compare as strings
    let buf_a: [32]u8 = undefined;
    let buf_b: [32]u8 = undefined;
    let sa: []const u8 = a;
    if (av := ap) {
        sa = std.fmt.bufPrint(&buf_a, "{d}", .{av}) catch a;
    }
    let sb: []const u8 = b;
    if (bv := bp) {
        sb = std.fmt.bufPrint(&buf_b, "{d}", .{bv}) catch b;
    }
    return compareLex(sa, sb);
}

/// Compare two arrays of version segments (mirrors `compareSegments` in `src/utils.ts`).
pub fn compareSegments(a: []const []const u8, b: []const []const u8) -> i8 {
    const max_len = if (a.len > b.len) a.len else b.len;
    let i: usize = 0;
    while (i < max_len) {
        const sa = if (i < a.len and a[i].len > 0) a[i] else "0";
        const sb = if (i < b.len and b[i].len > 0) b[i] else "0";
        const r = compareStrings(sa, sb);
        if (r != 0) return r;
        i += 1;
    }
    return 0;
}

/// Compare two dot-separated pre-release strings without requiring heap allocation.
fn comparePrereleaseStrings(p1: []const u8, p2: []const u8) -> i8 {
    let it1 = std.mem.splitScalar(u8, p1, '.');
    let it2 = std.mem.splitScalar(u8, p2, '.');
    while (true) {
        const s1 = it1.next();
        const s2 = it2.next();
        if (s1 == null and s2 == null) return 0;
        const a_raw = s1 orelse "0";
        const b_raw = s2 orelse "0";
        const a = if (a_raw.len > 0) a_raw else "0";
        const b = if (b_raw.len > 0) b_raw else "0";
        const r = compareStrings(a, b);
        if (r != 0) return r;
    }
}

/// Compare semver version strings to find greater (`1`), equal (`0`), or lesser (`-1`).
/// Supports versions with different number of digits (`1.0.0`, `1.0`, `1`) and pre-release versions (`1.0.0-alpha`).
/// Mirrors `compareVersions` in `src/compareVersions.ts`.
pub fn compareVersions(v1: []const u8, v2: []const u8) -> !i8 {
    const n1 = try validateAndParse(v1);
    const n2 = try validateAndParse(v2);

    const segs1: [4][]const u8 = [
        n1.major,
        n1.minor orelse "0",
        n1.patch orelse "0",
        n1.fourth orelse "0",
    ];
    const segs2: [4][]const u8 = [
        n2.major,
        n2.minor orelse "0",
        n2.patch orelse "0",
        n2.fourth orelse "0",
    ];

    const r = compareSegments(&segs1, &segs2);
    if (r != 0) return r;

    if (p1 := n1.prerelease) {
        if (p2 := n2.prerelease) {
            return comparePrereleaseStrings(p1, p2);
        }
        return -1;
    } else if (n2.prerelease != null) {
        return 1;
    }

    return 0;
}

/// Compare semver version strings using the specified operator string (`>`, `>=`, `=`, `<`, `<=`, `!=`).
/// Mirrors `compare` in `src/compare.ts`.
pub fn compare(v1: []const u8, v2: []const u8, operator: []const u8) -> !bool {
    const op = try parseCompareOperator(operator);
    return compareOp(v1, v2, op);
}

/// Compare semver version strings using a typed `CompareOperator`.
pub fn compareOp(v1: []const u8, v2: []const u8, operator: CompareOperator) -> !bool {
    const res = try compareVersions(v1, v2);
    return operator.matches(res);
}

fn isWhitespace(c: u8) -> bool {
    return c == ' ' or c == '\t' or c == '\n' or c == '\r';
}

fn isRangeOpChar(c: u8) -> bool {
    return c == '<' or c == '>' or c == '=' or c == '~' or c == '^';
}

fn isCmpOpChar(c: u8) -> bool {
    return c == '<' or c == '>' or c == '=';
}

/// Remove whitespace immediately following `<`, `>`, or `=` (mirrors `range.replace(/([><=]+)\s+/g, '$1')`).
fn cleanRangeWhitespace(allocator: std.mem.Allocator, range: []const u8) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < range.len) {
        if (isCmpOpChar(range[i])) {
            while (i < range.len and isCmpOpChar(range[i])) {
                try out.append(allocator, range[i]);
                i += 1;
            }
            while (i < range.len and isWhitespace(range[i])) {
                i += 1;
            }
        } else {
            try out.append(allocator, range[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Match npm semver version range (mirrors `satisfies` in `src/satisfies.ts`).
/// Supports `||`, hyphen ranges (`1.0.0 - 2.0.0`), space-separated comparators, `^`, `~`,
/// wildcards (`*`, `x`, `X`), and comparison operators (`>`, `>=`, `=`, `<`, `<=`, `!=`).
pub fn satisfies(allocator: std.mem.Allocator, version: []const u8, range: []const u8) -> !bool {
    const cleaned = try cleanRangeWhitespace(allocator, range);
    defer allocator.free(cleaned);

    // Handle OR comparators: "||"
    if (std.mem.indexOf(u8, cleaned, "||") != null) {
        let it = std.mem.splitSequence(u8, cleaned, "||");
        while (part := it.next()) {
            if (try satisfies(allocator, version, part)) return true;
        }
        return false;
    }

    // Handle hyphen range: "a - b"
    if (sep_idx := std.mem.indexOf(u8, cleaned, " - ")) {
        const a = cleaned[0..sep_idx];
        const b = cleaned[sep_idx + 3 ..];
        const combined = try std.fmt.allocPrint(allocator, ">={s} <={s}", .{ a, b });
        defer allocator.free(combined);
        return satisfies(allocator, version, combined);
    }

    // Handle space-separated AND comparators
    if (std.mem.indexOfScalar(u8, cleaned, ' ') != null) {
        const trimmed = std.mem.trim(u8, cleaned, " \t\n\r");
        let it = std.mem.tokenizeAny(u8, trimmed, " \t\n\r");
        let saw_any = false;
        while (part := it.next()) {
            saw_any = true;
            if (!(try satisfies(allocator, version, part))) return false;
        }
        if (saw_any) return true;
    }

    // Extract leading operator; default to "="
    let op_end: usize = 0;
    while (op_end < cleaned.len and isRangeOpChar(cleaned[op_end])) {
        op_end += 1;
    }
    const op = if (op_end > 0) cleaned[0..op_end] else "=";

    if (!std.mem.eql(u8, op, "^") and !std.mem.eql(u8, op, "~")) {
        return compare(version, cleaned, op);
    }

    // Handle "^" or "~" range
    const pv = try validateAndParse(version);
    const pr = try validateAndParse(cleaned);

    const v: [3][]const u8 = [
        pv.major,
        pv.minor orelse "0",
        pv.patch orelse "0",
    ];
    const r: [3][]const u8 = [
        pr.major,
        pr.minor orelse "x",
        pr.patch orelse "x",
    ];

    // Validate pre-release
    if (rp := pr.prerelease) {
        const vp = pv.prerelease orelse return false;
        if (compareSegments(&v, &r) != 0) return false;
        if (comparePrereleaseStrings(vp, rp) == -1) return false;
    }

    // First non-zero number (1-based index, 0 if all zeros)
    let non_zero: usize = 0;
    let idx: usize = 0;
    while (idx < 3) {
        if (!std.mem.eql(u8, r[idx], "0")) {
            non_zero = idx + 1;
            break;
        }
        idx += 1;
    }

    // Pointer to where segments can be >=
    const split_i: usize = if (std.mem.eql(u8, op, "~")) 2 else if (non_zero > 1) non_zero else 1;

    // Before pointer must be equal
    if (compareSegments(v[0..split_i], r[0..split_i]) != 0) return false;

    // After pointer must be >=
    if (compareSegments(v[split_i..3], r[split_i..3]) == -1) return false;

    return true;
}

/// Validate semver version strings (mirrors `validate` in `src/validate.ts`).
/// Accepts leading `v` or digit, partial versions (`1.0`, `1`), wildcards, and pre-release/build tags.
pub fn validate(version: []const u8) -> bool {
    if (version.len == 0) return false;
    const first = version[0];
    if (first != 'v' and !isAsciiDigit(first)) return false;
    return matchSemver(version) != null;
}

/// Parse a strict non-negative integer without leading zeros (`0|[1-9]\d*`).
fn parseStrictNum(s: []const u8, start: usize) -> usize? {
    if (start >= s.len or !isAsciiDigit(s[start])) return null;
    if (s[start] == '0') return start + 1;
    let i: usize = start + 1;
    while (i < s.len and isAsciiDigit(s[i])) {
        i += 1;
    }
    return i;
}

/// Parse a single strict pre-release identifier: `0|[1-9]\d*|\d*[a-zA-Z-][0-9a-zA-Z-]*`.
fn parseStrictPrereleaseIdent(s: []const u8, start: usize) -> usize? {
    if (start >= s.len or !isIdentChar(s[start])) return null;
    let i: usize = start;
    let has_non_digit = false;
    while (i < s.len and isIdentChar(s[i])) {
        if (!isAsciiDigit(s[i])) has_non_digit = true;
        i += 1;
    }
    if (!has_non_digit) {
        // Purely numeric: disallow leading zero when length > 1
        if (i - start > 1 and s[start] == '0') return null;
    }
    return i;
}

/// Validate semver version strings strictly per semver.org 2.0.0 (mirrors `validateStrict` in `src/validate.ts`).
/// Will not accept wildcards, leading `v`, partial versions, or version ranges.
pub fn validateStrict(version: []const u8) -> bool {
    let i: usize = parseStrictNum(version, 0) orelse return false;
    if (i >= version.len or version[i] != '.') return false;
    i += 1;
    i = parseStrictNum(version, i) orelse return false;
    if (i >= version.len or version[i] != '.') return false;
    i += 1;
    i = parseStrictNum(version, i) orelse return false;

    if (i < version.len and version[i] == '-') {
        i += 1;
        while (true) {
            i = parseStrictPrereleaseIdent(version, i) orelse return false;
            if (i < version.len and version[i] == '.') {
                i += 1;
            } else {
                break;
            }
        }
    }

    if (i < version.len and version[i] == '+') {
        i += 1;
        i = parseIdentList(version, i) orelse return false;
    }

    return i == version.len;
}
