// Source: npm/stackframe@1.3.4 (https://github.com/stacktracejs/stackframe, MIT) | Upstream LOC: 143 -> CP LOC: 341 (238.5%)

const std = @import("std");

/// Error set for `StackFrame` validation and parsing operations.
pub const StackFrameError = error{
    InvalidNumber,
    InvalidArgs,
    InvalidEvalOrigin,
    OutOfMemory,
};

/// Returns `true` if `s` represents a finite base-10 numeric string (mirror of `_isNumber`).
pub fn isNumberString(s: []const u8): bool {
    let trimmed = std.mem.trim(u8, s, " \t\r\n");
    if (trimmed.len == 0) return false;
    let parsed = std.fmt.parseFloat(f64, trimmed) catch return false;
    return !std.math.isNan(parsed) && !std.math.isInf(parsed);
}

/// Capitalizes the first ASCII character of `s` (mirror of `_capitalize`).
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn capitalize(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try allocator.dupe(u8, s);
    if (out.len > 0 && out[0] >= 'a' && out[0] <= 'z') {
        out[0] = out[0] - 32;
    }
    return out;
}

/// Options accepted by `StackFrame.init` (1:1 mirror of `StackFrame.StackFrameOptions`).
pub struct StackFrameOptions {
    pub isConstructor: bool? = null,
    pub isEval: bool? = null,
    pub isNative: bool? = null,
    pub isToplevel: bool? = null,
    pub columnNumber: i64? = null,
    pub lineNumber: i64? = null,
    pub fileName: ([]const u8)? = null,
    pub functionName: ([]const u8)? = null,
    pub source: ([]const u8)? = null,
    pub args: ([]const []const u8)? = null,
    pub evalOrigin: (*const StackFrame)? = null,
}

/// Owned result returned by `StackFrame.fromString`, carrying the parsed `StackFrame`
/// and any heap-allocated `args` slice so the caller can cleanly call `.deinit()`.
pub struct ParsedStackFrame {
    pub allocator: std.mem.Allocator,
    pub frame: StackFrame,
    pub owned_args: ([]const []const u8)? = null,

    /// Frees the parsed `args` slice if one was allocated.
    pub fn deinit(*_) {
        if (a := _.owned_args) {
            _.allocator.free(a);
            _.owned_args = null;
            _.frame.args = null;
        }
    }
}

/// Representation of a single call stack frame (1:1 mirror of `stackframe`).
pub struct StackFrame {
    pub isConstructor: bool? = null,
    pub isEval: bool? = null,
    pub isNative: bool? = null,
    pub isToplevel: bool? = null,
    pub columnNumber: i64? = null,
    pub lineNumber: i64? = null,
    pub fileName: ([]const u8)? = null,
    pub functionName: ([]const u8)? = null,
    pub source: ([]const u8)? = null,
    pub args: ([]const []const u8)? = null,
    pub evalOrigin: (*const StackFrame)? = null,

    /// Creates an empty `StackFrame` with all properties unset (`null`).
    pub static fn empty(): StackFrame {
        return StackFrame{};
    }

    /// Constructs a `StackFrame` from `opts` (1:1 mirror of `new StackFrame(obj)`).
    pub static fn init(opts: StackFrameOptions): StackFrame {
        let sf = StackFrame{};
        if (v := opts.isConstructor) sf.setIsConstructor(v);
        if (v := opts.isEval) sf.setIsEval(v);
        if (v := opts.isNative) sf.setIsNative(v);
        if (v := opts.isToplevel) sf.setIsToplevel(v);
        if (v := opts.columnNumber) sf.setColumnNumber(v);
        if (v := opts.lineNumber) sf.setLineNumber(v);
        if (v := opts.fileName) sf.setFileName(v);
        if (v := opts.functionName) sf.setFunctionName(v);
        if (v := opts.source) sf.setSource(v);
        if (v := opts.args) sf.setArgs(v);
        if (v := opts.evalOrigin) sf.setEvalOrigin(v);
        return sf;
    }

    // --- Boolean property getters & setters ---

    pub fn getIsConstructor(): bool? {
        return _.isConstructor;
    }

    pub fn setIsConstructor(*_, v: bool) {
        _.isConstructor = v;
    }

    pub fn getIsEval(): bool? {
        return _.isEval;
    }

    pub fn setIsEval(*_, v: bool) {
        _.isEval = v;
    }

    pub fn getIsNative(): bool? {
        return _.isNative;
    }

    pub fn setIsNative(*_, v: bool) {
        _.isNative = v;
    }

    pub fn getIsToplevel(): bool? {
        return _.isToplevel;
    }

    pub fn setIsToplevel(*_, v: bool) {
        _.isToplevel = v;
    }

    // --- Numeric property getters & setters ---

    pub fn getColumnNumber(): i64? {
        return _.columnNumber;
    }

    pub fn setColumnNumber(*_, v: i64) {
        _.columnNumber = v;
    }

    /// Parses and sets `columnNumber` from a string, returning `InvalidNumber` if non-numeric.
    pub fn setColumnNumberFromString(*_, s: []const u8): !void {
        if (!isNumberString(s)) return StackFrameError.InvalidNumber;
        let trimmed = std.mem.trim(u8, s, " \t\r\n");
        let parsed = std.fmt.parseInt(i64, trimmed, 10) catch return StackFrameError.InvalidNumber;
        _.columnNumber = parsed;
    }

    pub fn getLineNumber(): i64? {
        return _.lineNumber;
    }

    pub fn setLineNumber(*_, v: i64) {
        _.lineNumber = v;
    }

    /// Parses and sets `lineNumber` from a string, returning `InvalidNumber` if non-numeric.
    pub fn setLineNumberFromString(*_, s: []const u8): !void {
        if (!isNumberString(s)) return StackFrameError.InvalidNumber;
        let trimmed = std.mem.trim(u8, s, " \t\r\n");
        let parsed = std.fmt.parseInt(i64, trimmed, 10) catch return StackFrameError.InvalidNumber;
        _.lineNumber = parsed;
    }

    // --- String property getters & setters ---

    pub fn getFileName(): ([]const u8)? {
        return _.fileName;
    }

    pub fn setFileName(*_, v: []const u8) {
        _.fileName = v;
    }

    pub fn getFunctionName(): ([]const u8)? {
        return _.functionName;
    }

    pub fn setFunctionName(*_, v: []const u8) {
        _.functionName = v;
    }

    pub fn getSource(): ([]const u8)? {
        return _.source;
    }

    pub fn setSource(*_, v: []const u8) {
        _.source = v;
    }

    // --- Array & Object property getters & setters ---

    pub fn getArgs(): ([]const []const u8)? {
        return _.args;
    }

    pub fn setArgs(*_, v: []const []const u8) {
        _.args = v;
    }

    pub fn getEvalOrigin(): (*const StackFrame)? {
        return _.evalOrigin;
    }

    pub fn setEvalOrigin(*_, v: *const StackFrame) {
        _.evalOrigin = v;
    }

    /// Formats the `StackFrame` identically to upstream `StackFrame.prototype.toString()`.
    /// Caller owns the returned slice and must free it with `allocator.free`.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let file_name = _.fileName ?? "";
        let func_name = _.functionName ?? "";

        let line_buf: [32]u8 = undefined;
        let line_str: []const u8 = "";
        if (ln := _.lineNumber) {
            if (ln != 0) {
                line_str = std.fmt.bufPrint(&line_buf, "{d}", .{ln}) catch "";
            }
        }

        let col_buf: [32]u8 = undefined;
        let col_str: []const u8 = "";
        if (cn := _.columnNumber) {
            if (cn != 0) {
                col_str = std.fmt.bufPrint(&col_buf, "{d}", .{cn}) catch "";
            }
        }

        let is_eval = _.isEval ?? false;
        if (is_eval) {
            if (file_name.len > 0) {
                return std.fmt.allocPrint(allocator, "[eval] ({s}:{s}:{s})", .{ file_name, line_str, col_str });
            }
            return std.fmt.allocPrint(allocator, "[eval]:{s}:{s}", .{ line_str, col_str });
        }
        if (func_name.len > 0) {
            return std.fmt.allocPrint(allocator, "{s} ({s}:{s}:{s})", .{ func_name, file_name, line_str, col_str });
        }
        return std.fmt.allocPrint(allocator, "{s}:{s}:{s}", .{ file_name, line_str, col_str });
    }

    /// Parses a serialized stack frame string such as `"fn(a,b)@file.js:10:5"`
    /// (1:1 mirror of `StackFrame.fromString(str)`).
    /// Call `.deinit()` on the returned `ParsedStackFrame` to release the `args` slice.
    pub static fn fromString(allocator: std.mem.Allocator, str: []const u8): !ParsedStackFrame {
        let args_start_opt = std.mem.indexOfScalar(u8, str, '(');
        let args_end_opt = std.mem.lastIndexOfScalar(u8, str, ')');

        let func_name: []const u8 = "";
        let args_slice: ([]const []const u8)? = null;
        let loc_str: []const u8 = str;

        if (args_start_opt != null && args_end_opt != null && args_end_opt.? >= args_start_opt.?) {
            let args_start = args_start_opt.?;
            let args_end = args_end_opt.?;
            func_name = str[0..args_start];
            let raw_args = str[(args_start + 1)..args_end];

            let arg_list = std.ArrayList([]const u8).empty;
            errdefer arg_list.deinit(allocator);

            let it = std.mem.splitScalar(u8, raw_args, ',');
            while (part := it.next()) {
                try arg_list.append(allocator, part);
            }
            args_slice = try arg_list.toOwnedSlice(allocator);
            loc_str = str[(args_end + 1)..];
        }

        let file_name: ([]const u8)? = null;
        let line_num: i64? = null;
        let col_num: i64? = null;

        if (loc_str.len > 1 && loc_str[0] == '@') {
            let rest = loc_str[1..];
            // Parse trailing :(\d+) (optional) and second trailing :(\d+) (optional)
            // matching /@(.+?)(?::(\d+))?(?::(\d+))?$/
            let end_idx = rest.len;
            let last_num: i64? = null;
            let prev_num: i64? = null;

            if (m1 := parseTrailingDigitsColon(rest[0..end_idx])) {
                last_num = m1.value;
                end_idx = m1.colon_idx;
                if (m2 := parseTrailingDigitsColon(rest[0..end_idx])) {
                    prev_num = m2.value;
                    end_idx = m2.colon_idx;
                }
            }

            if (prev_num != null) {
                line_num = prev_num;
                col_num = last_num;
            } else if (last_num != null) {
                line_num = last_num;
            }

            if (end_idx > 0) {
                file_name = rest[0..end_idx];
            }
        }

        let frame = StackFrame.init(StackFrameOptions{
            functionName: func_name,
            args: args_slice,
            fileName: file_name,
            lineNumber: line_num,
            columnNumber: col_num,
        });

        return ParsedStackFrame{
            allocator: allocator,
            frame: frame,
            owned_args: args_slice,
        };
    }
}

struct TrailingColonMatch {
    colon_idx: usize,
    value: i64,
}

/// Internal helper matching `(?::(\d+))$` at the end of `s`, requiring a non-empty prefix before `:`.
fn parseTrailingDigitsColon(s: []const u8): TrailingColonMatch? {
    let colon_opt = std.mem.lastIndexOfScalar(u8, s, ':');
    if (colon_opt == null) return null;
    let colon_idx = colon_opt.?;
    if (colon_idx == 0) return null;
    let digits = s[(colon_idx + 1)..];
    if (digits.len == 0) return null;
    for (ch of digits) {
        if (ch < '0' || ch > '9') return null;
    }
    let val = std.fmt.parseInt(i64, digits, 10) catch return null;
    return TrailingColonMatch{ colon_idx: colon_idx, value: val };
}
