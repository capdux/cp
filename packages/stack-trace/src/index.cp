// Source: npm/stack-trace@1.0.0 (https://github.com/felixge/node-stack-trace, MIT) | Upstream LOC: 162 -> CP LOC: 187 (115.4%)
const std = @import("std");

pub struct ErrorLike {
    pub stack: ([]const u8)? = null,
}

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

    pub fn getThis(): ([]const u8)? { return _.this_val; }
    pub fn getTypeName(): ([]const u8)? { return _.typeName; }
    pub fn getFunctionName(): ([]const u8)? { return _.functionName; }
    pub fn getMethodName(): ([]const u8)? { return _.methodName; }
    pub fn getFileName(): ([]const u8)? { return _.fileName; }
    pub fn getLineNumber(): i64? { return _.lineNumber; }
    pub fn getColumnNumber(): i64? { return _.columnNumber; }
    pub fn getFunction(): ([]const u8)? { return _.function_val; }
    pub fn getEvalOrigin(): ([]const u8)? { return _.evalOrigin; }
    pub fn isTopLevel(): bool? { return _.topLevel; }
    pub fn isEval(): bool? { return _.eval_flag; }
    pub fn isNative(): bool? { return _.native_flag; }
    pub fn isConstructor(): bool? { return _.constructor_flag; }
}

pub const CallSiteProperties = CallSite;
pub fn createParsedCallSite(properties: CallSiteProperties): CallSite { return properties; }

fn isSpace(ch: u8): bool { return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n'; }

fn hasColonSpace(s: []const u8): bool {
    let i: usize = 0;
    while (i + 1 < s.len) {
        if (s[i] == ':' && isSpace(s[i + 1])) return true;
        i += 1;
    }
    return false;
}

fn isExcludedScheme(s: []const u8): bool {
    return std.mem.startsWith(u8, s, "http://") || std.mem.startsWith(u8, s, "https://") ||
        std.mem.startsWith(u8, s, "ftp://") || std.mem.startsWith(u8, s, "data://") ||
        std.mem.startsWith(u8, s, "blob://") || std.mem.startsWith(u8, s, "node:");
}

fn isDashedSeparator(line: []const u8): bool {
    let i: usize = 0;
    while (i < line.len && isSpace(line[i])) i += 1;
    let dashes: usize = 0;
    while (i < line.len && line[i] == '-') { dashes += 1; i += 1; }
    return dashes >= 4 && i == line.len;
}

const SourceLoc = struct { file: []const u8, line: i64?, col: i64? };

fn parseSourceLocation(input: []const u8): SourceLoc? {
    if (input.len == 0) return null;
    let d1 = input.len;
    while (d1 > 0 && std.ascii.isDigit(input[d1 - 1])) d1 -= 1;
    if (d1 == input.len || d1 == 0 || input[d1 - 1] != ':') return null;
    let num1 = input[d1..];
    let before1 = input[0 .. d1 - 1];
    if (before1.len == 0) return null;

    let d2 = before1.len;
    while (d2 > 0 && std.ascii.isDigit(before1[d2 - 1])) d2 -= 1;
    if (d2 < before1.len && d2 > 0 && before1[d2 - 1] == ':' && d2 > 1) {
        return SourceLoc{
            .file = before1[0 .. d2 - 1],
            .line = std.fmt.parseInt(i64, before1[d2..], 10) catch null,
            .col = std.fmt.parseInt(i64, num1, 10) catch null,
        };
    }
    return SourceLoc{ .file = before1, .line = std.fmt.parseInt(i64, num1, 10) catch null, .col = null };
}

fn parseAtLine(line: []const u8): CallSite? {
    let at_pos = std.mem.indexOf(u8, line, "at ") orelse return null;
    let rest = line[at_pos + 3 ..];
    if (rest.len == 0) return null;

    let fn_raw: ([]const u8)? = null;
    let loc_raw = rest;
    if (open := std.mem.indexOfScalar(u8, rest, '(')) {
        if (open > 0 && isSpace(rest[open - 1])) {
            let end = open;
            while (end > 0 && isSpace(rest[end - 1])) end -= 1;
            if (end > 0) {
                fn_raw = rest[0..end];
                let inner = rest[open + 1 ..];
                loc_raw = if (inner.len > 0 && inner[inner.len - 1] == ')') inner[0 .. inner.len - 1] else inner;
            }
        }
    } else if (rest[rest.len - 1] == ')') {
        loc_raw = rest[0 .. rest.len - 1];
    }

    let cs = CallSite{};
    if (loc := parseSourceLocation(loc_raw)) {
        cs.fileName = loc.file;
        cs.lineNumber = loc.line;
        cs.columnNumber = loc.col;
    } else if (std.mem.eql(u8, loc_raw, "native")) {
        cs.native_flag = true;
    }

    if (raw_fn := fn_raw) {
        cs.functionName = raw_fn;
        if (last_dot := std.mem.lastIndexOfScalar(u8, raw_fn, '.')) {
            let m_start = if (last_dot > 0 && raw_fn[last_dot - 1] == '.') last_dot - 1 else last_dot;
            if (m_start > 0) {
                let obj = raw_fn[0..m_start];
                let m = raw_fn[m_start + 1 ..];
                if (mod_idx := std.mem.indexOf(u8, obj, ".Module")) {
                    if (mod_idx > 0) { cs.functionName = raw_fn[mod_idx + 1 ..]; obj = obj[0..mod_idx]; }
                }
                cs.typeName = obj;
                cs.methodName = m;
                if (std.mem.eql(u8, m, "<anonymous>")) { cs.methodName = null; cs.functionName = null; }
            }
        }
    }
    return cs;
}

pub fn parseStack(allocator: std.mem.Allocator, stack: []const u8): ![]CallSite {
    if (stack.len == 0) return unsafe { allocator.alloc(CallSite, 0) };
    let frames = std.ArrayList(CallSite).empty;
    errdefer frames.deinit(allocator);

    let iter = std.mem.splitScalar(u8, stack, '\n');
    if (first := iter.next()) {
        if (!hasColonSpace(first) && !isExcludedScheme(first)) {
            if (loc := parseSourceLocation(first)) {
                try frames.append(allocator, CallSite{ .fileName = loc.file, .lineNumber = loc.line, .columnNumber = loc.col });
            }
        }
    }
    while (line := iter.next()) {
        if (isDashedSeparator(line)) {
            try frames.append(allocator, CallSite{ .fileName = line, .native_flag = null });
        } else if (cs := parseAtLine(line)) {
            try frames.append(allocator, cs);
        }
    }
    return frames.toOwnedSlice(allocator);
}

pub fn parse(allocator: std.mem.Allocator, err: ErrorLike): ![]CallSite {
    let stack = err.stack orelse return unsafe { allocator.alloc(CallSite, 0) };
    return parseStack(allocator, stack);
}

pub fn getFromStack(allocator: std.mem.Allocator, stack: []const u8, below_fn: ([]const u8)?): ![]CallSite {
    let all = try parseStack(allocator, stack);
    let target = below_fn orelse return all;
    let i: usize = 0;
    while (i < all.len) {
        if (fname := all[i].getFunctionName()) {
            if (std.mem.eql(u8, fname, target)) {
                let sliced = try unsafe { allocator.alloc(CallSite, all.len - (i + 1)) };
                @memcpy(sliced, all[i + 1 ..]);
                unsafe { allocator.free(all); }
                return sliced;
            }
        }
        i += 1;
    }
    return all;
}

pub fn get(allocator: std.mem.Allocator, below_fn: ([]const u8)?): ![]CallSite {
    * = below_fn;
    return unsafe { allocator.alloc(CallSite, 0) };
}
