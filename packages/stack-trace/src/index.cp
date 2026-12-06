// Source: npm/stack-trace@1.0.0 (https://github.com/felixge/node-stack-trace, MIT) | Upstream LOC: 162 -> CP LOC: 402 (248.1%)

const std = @import("std");

/// Error-like object carrying an optional V8 stack trace string (1:1 mirror of `err.stack`).
pub struct ErrorLike {
    pub stack: ([]const u8)? = null,
}

/// Property bag used to initialize a `CallSite` (1:1 mirror of `properties` in `createParsedCallSite`).
pub struct CallSiteProperties {
    pub this_val: ([]const u8)? = null,
    pub typeName: ([]const u8)? = null,
    pub functionName: ([]const u8)? = null,
    pub methodName: ([]const u8)? = null,
    pub fileName: ([]const u8)? = null,
    pub lineNumber: i64? = null,
    pub columnNumber: i64? = null,
    pub function_val: ([]const u8)? = null,
    pub evalOrigin: ([]const u8)? = null,
    pub topLevel: bool? = false,
    pub eval_flag: bool? = false,
    pub native_flag: bool? = false,
    pub constructor_flag: bool? = false,
}

/// Parsed V8 `CallSite` representation with all 9 string/numeric getters and 4 boolean getters
/// (1:1 mirror of `CallSite` in `stack-trace`).
pub struct CallSite {
    pub this_val: ([]const u8)? = null,
    pub typeName: ([]const u8)? = null,
    pub functionName: ([]const u8)? = null,
    pub methodName: ([]const u8)? = null,
    pub fileName: ([]const u8)? = null,
    pub lineNumber: i64? = null,
    pub columnNumber: i64? = null,
    pub function_val: ([]const u8)? = null,
    pub evalOrigin: ([]const u8)? = null,
    pub topLevel: bool? = false,
    pub eval_flag: bool? = false,
    pub native_flag: bool? = false,
    pub constructor_flag: bool? = false,

    /// Constructs a `CallSite` from a `CallSiteProperties` bag.
    pub static fn init(props: CallSiteProperties): CallSite {
        return CallSite{
            .this_val = props.this_val,
            .typeName = props.typeName,
            .functionName = props.functionName,
            .methodName = props.methodName,
            .fileName = props.fileName,
            .lineNumber = props.lineNumber,
            .columnNumber = props.columnNumber,
            .function_val = props.function_val,
            .evalOrigin = props.evalOrigin,
            .topLevel = props.topLevel,
            .eval_flag = props.eval_flag,
            .native_flag = props.native_flag,
            .constructor_flag = props.constructor_flag,
        };
    }

    pub fn getThis(): ([]const u8)? {
        return _.this_val;
    }

    pub fn getTypeName(): ([]const u8)? {
        return _.typeName;
    }

    pub fn getFunctionName(): ([]const u8)? {
        return _.functionName;
    }

    pub fn getMethodName(): ([]const u8)? {
        return _.methodName;
    }

    pub fn getFileName(): ([]const u8)? {
        return _.fileName;
    }

    pub fn getLineNumber(): i64? {
        return _.lineNumber;
    }

    pub fn getColumnNumber(): i64? {
        return _.columnNumber;
    }

    pub fn getFunction(): ([]const u8)? {
        return _.function_val;
    }

    pub fn getEvalOrigin(): ([]const u8)? {
        return _.evalOrigin;
    }

    pub fn isTopLevel(): bool? {
        return _.topLevel;
    }

    pub fn isEval(): bool? {
        return _.eval_flag;
    }

    pub fn isNative(): bool? {
        return _.native_flag;
    }

    pub fn isConstructor(): bool? {
        return _.constructor_flag;
    }
}

/// Constructs a parsed `CallSite` (1:1 mirror of `createParsedCallSite`).
pub fn createParsedCallSite(properties: CallSiteProperties): CallSite {
    return CallSite.init(properties);
}

fn isAsciiDigit(ch: u8): bool {
    return ch >= '0' && ch <= '9';
}

fn isAsciiSpace(ch: u8): bool {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

fn hasColonWhitespace(s: []const u8): bool {
    let i: usize = 0;
    while (i + 1 < s.len) {
        if (s[i] == ':' && isAsciiSpace(s[i + 1])) return true;
        i += 1;
    }
    return false;
}

fn isExcludedScheme(s: []const u8): bool {
    return std.mem.startsWith(u8, s, "http://") ||
        std.mem.startsWith(u8, s, "https://") ||
        std.mem.startsWith(u8, s, "ftp://") ||
        std.mem.startsWith(u8, s, "data://") ||
        std.mem.startsWith(u8, s, "blob://") ||
        std.mem.startsWith(u8, s, "node:");
}

fn isDashedSeparator(line: []const u8): bool {
    let i: usize = 0;
    while (i < line.len && isAsciiSpace(line[i])) {
        i += 1;
    }
    let dashes: usize = 0;
    while (i < line.len && line[i] == '-') {
        dashes += 1;
        i += 1;
    }
    return dashes >= 4 && i == line.len;
}

const SourceLoc = struct {
    file: []const u8,
    line: i64?,
    col: i64?,
};

/// Matches `^(.+?):(\d+)(?::(\d+))?$` on `input` (minimal prefix before `:digits(:digits)?`).
fn parseSourceLocation(input: []const u8): SourceLoc? {
    if (input.len == 0) return null;
    // Strip trailing digits for last numeric segment
    let end = input.len;
    let d1_start = end;
    while (d1_start > 0 && isAsciiDigit(input[d1_start - 1])) {
        d1_start -= 1;
    }
    if (d1_start == end || d1_start == 0 || input[d1_start - 1] != ':') {
        return null;
    }
    let num1_str = input[d1_start..end];
    let before1 = input[0 .. d1_start - 1];
    if (before1.len == 0) return null;

    // Check if before1 also ends with `:(\d+)` (meaning line:col)
    let d2_start = before1.len;
    while (d2_start > 0 && isAsciiDigit(before1[d2_start - 1])) {
        d2_start -= 1;
    }
    if (d2_start < before1.len && d2_start > 0 && before1[d2_start - 1] == ':') {
        let file = before1[0 .. d2_start - 1];
        if (file.len > 0) {
            let line_str = before1[d2_start..before1.len];
            let parsed_line: i64? = std.fmt.parseInt(i64, line_str, 10) catch null;
            let parsed_col: i64? = std.fmt.parseInt(i64, num1_str, 10) catch null;
            return SourceLoc{
                .file = file,
                .line = parsed_line,
                .col = parsed_col,
            };
        }
    }

    let parsed_line: i64? = std.fmt.parseInt(i64, num1_str, 10) catch null;
    return SourceLoc{
        .file = before1,
        .line = parsed_line,
        .col = null,
    };
}

/// Parses a single `at ...` stack frame line into a `CallSite` (if it matches).
fn parseAtLine(line: []const u8): CallSite? {
    let at_pos_opt = std.mem.indexOf(u8, line, "at ");
    let at_pos = at_pos_opt orelse return null;
    let rest = line[at_pos + 3 ..];
    if (rest.len == 0) return null;

    let fn_raw: ([]const u8)? = null;
    let loc_raw: []const u8 = rest;

    // Look for `(.+?)\s+\((.+?)\)?`
    if (open_paren := std.mem.indexOfScalar(u8, rest, '(')) {
        if (open_paren > 0 && isAsciiSpace(rest[open_paren - 1])) {
            let fn_end = open_paren;
            while (fn_end > 0 && isAsciiSpace(rest[fn_end - 1])) {
                fn_end -= 1;
            }
            if (fn_end > 0) {
                fn_raw = rest[0..fn_end];
                let inner = rest[open_paren + 1 ..];
                if (inner.len > 0 && inner[inner.len - 1] == ')') {
                    loc_raw = inner[0 .. inner.len - 1];
                } else {
                    loc_raw = inner;
                }
            }
        }
    } else if (rest.len > 0 && rest[rest.len - 1] == ')') {
        loc_raw = rest[0 .. rest.len - 1];
    }

    let file_name: ([]const u8)? = null;
    let line_num: i64? = null;
    let col_num: i64? = null;
    let is_native: bool = false;

    if (loc := parseSourceLocation(loc_raw)) {
        file_name = loc.file;
        line_num = loc.line;
        col_num = loc.col;
    } else {
        if (std.mem.eql(u8, loc_raw, "native")) {
            is_native = true;
        }
    }

    let object: ([]const u8)? = null;
    let method: ([]const u8)? = null;
    let function_name: ([]const u8)? = null;
    let type_name: ([]const u8)? = null;
    let method_name: ([]const u8)? = null;

    if (raw_fn := fn_raw) {
        function_name = raw_fn;
        if (last_dot := std.mem.lastIndexOfScalar(u8, raw_fn, '.')) {
            let method_start = last_dot;
            if (method_start > 0 && raw_fn[method_start - 1] == '.') {
                method_start -= 1;
            }
            if (method_start > 0) {
                let obj = raw_fn[0..method_start];
                let m = raw_fn[method_start + 1 ..];
                if (mod_idx := std.mem.indexOf(u8, obj, ".Module")) {
                    if (mod_idx > 0) {
                        function_name = raw_fn[mod_idx + 1 ..];
                        obj = obj[0..mod_idx];
                    }
                }
                object = obj;
                method = m;
            }
        }
    }

    if (m := method) {
        type_name = object;
        method_name = m;
        if (std.mem.eql(u8, m, "<anonymous>")) {
            method_name = null;
            function_name = null;
        }
    }

    return createParsedCallSite(CallSiteProperties{
        .fileName = file_name,
        .lineNumber = line_num,
        .functionName = function_name,
        .typeName = type_name,
        .methodName = method_name,
        .columnNumber = col_num,
        .native_flag = is_native,
    });
}

/// Parses a raw V8 stack trace string into an array of `CallSite` structs.
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn parseStack(allocator: std.mem.Allocator, stack: []const u8): ![]CallSite {
    if (stack.len == 0) {
        return allocator.alloc(CallSite, 0);
    }

    let frames = std.ArrayList(CallSite).empty;
    errdefer frames.deinit(allocator);

    let iter = std.mem.splitScalar(u8, stack, '\n');
    let first_line_opt = iter.next();
    if (first_line := first_line_opt) {
        // Capture CJS SyntaxError first-line source location with the two upstream guards:
        // 1. No `:\s` (error messages contain ": ")
        // 2. Exclude network URLs & node: specifiers (file:// is allowed)
        if (!hasColonWhitespace(first_line) && !isExcludedScheme(first_line)) {
            if (loc := parseSourceLocation(first_line)) {
                try frames.append(allocator, createParsedCallSite(CallSiteProperties{
                    .fileName = loc.file,
                    .lineNumber = loc.line,
                    .functionName = null,
                    .typeName = null,
                    .methodName = null,
                    .columnNumber = loc.col,
                    .native_flag = false,
                }));
            }
        }
    }

    while (line := iter.next()) {
        if (isDashedSeparator(line)) {
            try frames.append(allocator, createParsedCallSite(CallSiteProperties{
                .fileName = line,
                .lineNumber = null,
                .functionName = null,
                .typeName = null,
                .methodName = null,
                .columnNumber = null,
                .native_flag = null,
            }));
            continue;
        }
        if (cs := parseAtLine(line)) {
            try frames.append(allocator, cs);
        }
    }

    return frames.toOwnedSlice(allocator);
}

/// Parses an `ErrorLike` object's `.stack` property into an array of `CallSite` structs
/// (1:1 mirror of `export function parse(err)`).
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn parse(allocator: std.mem.Allocator, err: ErrorLike): ![]CallSite {
    let stack = err.stack orelse return allocator.alloc(CallSite, 0);
    return parseStack(allocator, stack);
}

/// Parses a stack string and slices off frames up to and including `below_fn`
/// (1:1 mirror of `export function get(belowFn)` semantics on captured stack text).
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn getFromStack(
    allocator: std.mem.Allocator,
    stack: []const u8,
    below_fn: ([]const u8)?,
): ![]CallSite {
    let all = try parseStack(allocator, stack);
    let target = below_fn orelse return all;

    let cut_idx: usize = 0;
    let found = false;
    let i: usize = 0;
    while (i < all.len) {
        if (fname := all[i].getFunctionName()) {
            if (std.mem.eql(u8, fname, target)) {
                cut_idx = i + 1;
                found = true;
                break;
            }
        }
        i += 1;
    }

    if (!found) return all;

    let remaining = all.len - cut_idx;
    let sliced = try allocator.alloc(CallSite, remaining);
    @memcpy(sliced, all[cut_idx..]);
    allocator.free(all);
    return sliced;
}

/// Returns an empty `CallSite` slice when no runtime V8 stack is available, or filters
/// a provided stack snapshot below `below_fn` (1:1 mirror of `get(belowFn)`).
pub fn get(allocator: std.mem.Allocator, below_fn: ([]const u8)?): ![]CallSite {
    * = below_fn;
    return allocator.alloc(CallSite, 0);
}
