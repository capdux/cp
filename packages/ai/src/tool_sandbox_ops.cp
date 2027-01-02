// Built-in Agent Tool Suite: Safe Recursive-Descent Math Evaluator, Virtual Sandbox FS Tools,
// ISO-8601 Date/Time Calculator, In-Memory Key-Value Scratchpad & ToolDefinition Factory
// (Production-grade 100% pure CP module for ai@7.1.1 migration).

import { ManagedVec, OwnedBytes } from "cap:col";
import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, stringifyJson, parseJson } from "./types.cp";
import {
    Schema,
    JsonSchema,
    SchemaProperty,
    jsonSchema,
    stringSchema,
    numberSchema,
    integerSchema,
    booleanSchema,
    objectSchema,
} from "./schema.cp";
import { ToolDefinition, ToolSet, ToolExecutionOptions, ToolExecOutput } from "./tool.cp";
import { SandboxSession, SandboxDirectoryEntry, SandboxFileStat } from "./tool_caller.cp";
import {
    startsWith,
    endsWith,
    containsStr,
    eqlIgnoreCase,
    toLowerAlloc,
    trimWhitespace,
    currentTimeMs,
    appendEscapedJsonString,
} from "./util.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

// ============================================================================
// Section 1: Safe Recursive-Descent Arithmetic & Expression Evaluator
// ============================================================================

pub enum MathTokenKind {
    Number,
    Ident,
    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Caret,
    LParen,
    RParen,
    Comma,
    Eof,
}

pub struct MathToken {
    kind: MathTokenKind = .Eof,
    text: string = "",
    number_val: f64 = 0.0,
    pos: usize = 0,
}

pub struct MathVar {
    name: string = "",
    value: f64 = 0.0,
}

pub struct MathEvalOptions {
    max_depth: usize = 64,
    max_steps: usize = 4096,
    allow_nan_inf: bool = false,
    variables: []const MathVar = [],
}

pub struct MathEvalResult {
    value: f64 = 0.0,
    steps_used: usize = 0,
    is_integer: bool = false,
    formatted: string = "",
}

fn isMathDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isMathIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

fn isMathIdentChar(c: u8): bool {
    return isMathIdentStart(c) || isMathDigit(c);
}

struct MathLexer {
    src: string = "",
    pos: usize = 0,

    pub static fn init(src: string): MathLexer {
        return MathLexer{ src: src, pos: 0 };
    }

    fn skipSpaces(*_) {
        while (_.pos < _.src.len) {
            let c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    pub fn nextToken(*_): !MathToken {
        _.skipSpaces();
        if (_.pos >= _.src.len) {
            return MathToken{ kind: .Eof, pos: _.pos };
        }
        let start = _.pos;
        let c = _.src[_.pos];

        switch (c) {
            '+' => { _.pos += 1; return MathToken{ kind: .Plus, text: "+", pos: start }; },
            '-' => { _.pos += 1; return MathToken{ kind: .Minus, text: "-", pos: start }; },
            '*' => { _.pos += 1; return MathToken{ kind: .Star, text: "*", pos: start }; },
            '/' => { _.pos += 1; return MathToken{ kind: .Slash, text: "/", pos: start }; },
            '%' => { _.pos += 1; return MathToken{ kind: .Percent, text: "%", pos: start }; },
            '^' => { _.pos += 1; return MathToken{ kind: .Caret, text: "^", pos: start }; },
            '(' => { _.pos += 1; return MathToken{ kind: .LParen, text: "(", pos: start }; },
            ')' => { _.pos += 1; return MathToken{ kind: .RParen, text: ")", pos: start }; },
            ',' => { _.pos += 1; return MathToken{ kind: .Comma, text: ",", pos: start }; },
            else => {},
        }

        if (isMathDigit(c) || (c == '.' && _.pos + 1 < _.src.len && isMathDigit(_.src[_.pos + 1]))) {
            let has_dot: bool = false;
            while (_.pos < _.src.len) {
                let ch = _.src[_.pos];
                if (isMathDigit(ch)) {
                    _.pos += 1;
                } else if (ch == '.' && !has_dot) {
                    has_dot = true;
                    _.pos += 1;
                } else {
                    break;
                }
            }
            // Optional scientific notation exponent (e.g. 1.5e-3)
            if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
                let exp_save = _.pos;
                _.pos += 1;
                if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) {
                    _.pos += 1;
                }
                let exp_digits: usize = 0;
                while (_.pos < _.src.len && isMathDigit(_.src[_.pos])) {
                    _.pos += 1;
                    exp_digits += 1;
                }
                if (exp_digits == 0) {
                    _.pos = exp_save;
                }
            }
            let slice = _.src[start.._.pos];
            let parsed = std.fmt.parseFloat(f64, slice) catch return error.InvalidNumberLiteral;
            return MathToken{ kind: .Number, text: slice, number_val: parsed, pos: start };
        }

        if (isMathIdentStart(c)) {
            while (_.pos < _.src.len && isMathIdentChar(_.src[_.pos])) {
                _.pos += 1;
            }
            return MathToken{ kind: .Ident, text: _.src[start.._.pos], pos: start };
        }

        return error.UnexpectedCharacter;
    }
}

struct MathParser {
    lexer: MathLexer,
    current: MathToken = MathToken{},
    opts: MathEvalOptions = MathEvalOptions{},
    depth: usize = 0,
    steps: usize = 0,

    pub static fn init(src: string, opts: MathEvalOptions): !MathParser {
        let lex = MathLexer.init(src);
        let first = try lex.nextToken();
        return MathParser{
            lexer: lex,
            current: first,
            opts: opts,
        };
    }

    fn advance(*_): !void {
        _.steps += 1;
        if (_.steps > _.opts.max_steps) return error.ExpressionStepLimitExceeded;
        _.current = try _.lexer.nextToken();
    }

    fn enterDepth(*_): !void {
        _.depth += 1;
        if (_.depth > _.opts.max_depth) return error.ExpressionDepthExceeded;
    }

    fn leaveDepth(*_) {
        if (_.depth > 0) _.depth -= 1;
    }

    fn resolveVariable(name: string): f64? {
        for (v of _.opts.variables) {
            if (strEq(v.name, name)) return v.value;
        }
        if (eqlIgnoreCase(name, "pi")) return std.math.pi;
        if (eqlIgnoreCase(name, "e")) return std.math.e;
        if (eqlIgnoreCase(name, "tau")) return std.math.tau;
        if (eqlIgnoreCase(name, "phi")) return 1.6180339887498948482;
        if (eqlIgnoreCase(name, "ln2")) return std.math.ln2;
        if (eqlIgnoreCase(name, "sqrt2")) return std.math.sqrt2;
        return null;
    }

    fn evalFunction(name: string, args: []const f64): !f64 {
        if (eqlIgnoreCase(name, "sqrt")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            if (args[0] < 0.0 && !_.opts.allow_nan_inf) return error.MathDomainError;
            return std.math.sqrt(args[0]);
        }
        if (eqlIgnoreCase(name, "abs")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            return @abs(args[0]);
        }
        if (eqlIgnoreCase(name, "sin")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            return @sin(args[0]);
        }
        if (eqlIgnoreCase(name, "cos")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            return @cos(args[0]);
        }
        if (eqlIgnoreCase(name, "tan")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            return @tan(args[0]);
        }
        if (eqlIgnoreCase(name, "log") || eqlIgnoreCase(name, "ln")) {
            if (args.len == 1) {
                if (args[0] <= 0.0 && !_.opts.allow_nan_inf) return error.MathDomainError;
                return @log(args[0]);
            }
            if (args.len == 2) {
                if ((args[0] <= 0.0 || args[1] <= 0.0 || args[1] == 1.0) && !_.opts.allow_nan_inf) {
                    return error.MathDomainError;
                }
                return @log(args[0]) / @log(args[1]);
            }
            return error.InvalidFunctionArity;
        }
        if (eqlIgnoreCase(name, "log10")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            if (args[0] <= 0.0 && !_.opts.allow_nan_inf) return error.MathDomainError;
            return @log10(args[0]);
        }
        if (eqlIgnoreCase(name, "log2")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            if (args[0] <= 0.0 && !_.opts.allow_nan_inf) return error.MathDomainError;
            return @log2(args[0]);
        }
        if (eqlIgnoreCase(name, "exp")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            return @exp(args[0]);
        }
        if (eqlIgnoreCase(name, "floor")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            return @floor(args[0]);
        }
        if (eqlIgnoreCase(name, "ceil")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            return @ceil(args[0]);
        }
        if (eqlIgnoreCase(name, "round")) {
            if (args.len != 1) return error.InvalidFunctionArity;
            return @round(args[0]);
        }
        if (eqlIgnoreCase(name, "min")) {
            if (args.len < 2) return error.InvalidFunctionArity;
            let best = args[0];
            let i: usize = 1;
            while (i < args.len) {
                if (args[i] < best) best = args[i];
                i += 1;
            }
            return best;
        }
        if (eqlIgnoreCase(name, "max")) {
            if (args.len < 2) return error.InvalidFunctionArity;
            let best = args[0];
            let i: usize = 1;
            while (i < args.len) {
                if (args[i] > best) best = args[i];
                i += 1;
            }
            return best;
        }
        if (eqlIgnoreCase(name, "clamp")) {
            if (args.len != 3) return error.InvalidFunctionArity;
            let v = args[0];
            let lo = args[1];
            let hi = args[2];
            if (lo > hi) return error.MathDomainError;
            if (v < lo) return lo;
            if (v > hi) return hi;
            return v;
        }
        if (eqlIgnoreCase(name, "pow")) {
            if (args.len != 2) return error.InvalidFunctionArity;
            return std.math.pow(f64, args[0], args[1]);
        }
        return error.UnknownMathFunction;
    }

    pub fn parseExpression(*_): !f64 {
        try _.enterDepth();
        defer _.leaveDepth();
        let left = try _.parseTerm();
        while (_.current.kind == .Plus || _.current.kind == .Minus) {
            let op = _.current.kind;
            try _.advance();
            let right = try _.parseTerm();
            if (op == .Plus) {
                left = left + right;
            } else {
                left = left - right;
            }
        }
        return left;
    }

    fn parseTerm(*_): !f64 {
        let left = try _.parsePower();
        while (_.current.kind == .Star || _.current.kind == .Slash || _.current.kind == .Percent) {
            let op = _.current.kind;
            try _.advance();
            let right = try _.parsePower();
            if (op == .Star) {
                left = left * right;
            } else if (op == .Slash) {
                if (right == 0.0 && !_.opts.allow_nan_inf) return error.DivisionByZero;
                left = left / right;
            } else {
                if (right == 0.0 && !_.opts.allow_nan_inf) return error.DivisionByZero;
                left = @rem(left, right);
            }
        }
        return left;
    }

    fn parsePower(*_): !f64 {
        let base = try _.parseUnary();
        if (_.current.kind == .Caret) {
            try _.advance();
            // Right-associative: 2^3^2 == 2^(3^2) == 512
            let exponent = try _.parsePower();
            return std.math.pow(f64, base, exponent);
        }
        return base;
    }

    fn parseUnary(*_): !f64 {
        if (_.current.kind == .Plus) {
            try _.advance();
            return try _.parseUnary();
        }
        if (_.current.kind == .Minus) {
            try _.advance();
            return -(try _.parseUnary());
        }
        return try _.parsePrimary();
    }

    fn parsePrimary(*_): !f64 {
        if (_.current.kind == .Number) {
            let val = _.current.number_val;
            try _.advance();
            return val;
        }
        if (_.current.kind == .LParen) {
            try _.advance();
            let val = try _.parseExpression();
            if (_.current.kind != .RParen) return error.UnmatchedParenthesis;
            try _.advance();
            return val;
        }
        if (_.current.kind == .Ident) {
            let name = _.current.text;
            try _.advance();
            if (_.current.kind == .LParen) {
                try _.advance();
                let args: [16]f64 = std.mem.zeroes([16]f64);
                let arg_count: usize = 0;
                if (_.current.kind != .RParen) {
                    while (true) {
                        if (arg_count >= 16) return error.TooManyFunctionArgs;
                        args[arg_count] = try _.parseExpression();
                        arg_count += 1;
                        if (_.current.kind == .Comma) {
                            try _.advance();
                        } else {
                            break;
                        }
                    }
                }
                if (_.current.kind != .RParen) return error.UnmatchedParenthesis;
                try _.advance();
                return try _.evalFunction(name, args[0..arg_count]);
            }
            if (v := _.resolveVariable(name)) {
                return v;
            }
            return error.UnknownMathVariable;
        }
        return error.UnexpectedToken;
    }
}

pub fn evalMathExpression(
    allocator: std.mem.Allocator,
    expr: string,
    opts: MathEvalOptions
): !MathEvalResult {
    let trimmed = trimWhitespace(expr);
    if (trimmed.len == 0) return error.EmptyExpression;

    let parser = try MathParser.init(trimmed, opts);
    let val = try parser.parseExpression();
    if (parser.current.kind != .Eof) return error.TrailingTokens;

    if (!opts.allow_nan_inf) {
        if (std.math.isNan(val) || std.math.isInf(val)) return error.NonFiniteResult;
    }

    let is_int = !std.math.isNan(val) && !std.math.isInf(val) &&
        @abs(val) < 9.0e15 && @floor(val) == val;
    let formatted: string = if (is_int)
        try std.fmt.allocPrint(allocator, "{d}", .{@as(i64, @intFromFloat(val))})
    else
        try std.fmt.allocPrint(allocator, "{d:.10}", .{val});

    return MathEvalResult{
        value: val,
        steps_used: parser.steps,
        is_integer: is_int,
        formatted: formatted,
    };
}

// ============================================================================
// Section 2: Virtual Filesystem Tool Suite (Backed by SandboxSession)
// ============================================================================

pub struct SandboxGrepMatch {
    path: string = "",
    line_number: usize = 0,
    column: usize = 0,
    line_text: string = "",
}

pub struct SandboxGrepOptions {
    case_sensitive: bool = true,
    max_matches: usize = 200,
    path_prefix: string = "",
}

pub fn isSafeSandboxPath(path: string): bool {
    if (path.len == 0 || path.len > 1024) return false;
    for (c of path) {
        if (c == 0) return false;
    }
    if (containsStr(path, "..")) return false;
    return true;
}

pub fn sandboxReadFile(
    allocator: std.mem.Allocator,
    session: *const SandboxSession,
    path: string,
    start_line_opt: usize?,
    end_line_opt: usize?
): !string {
    if (!isSafeSandboxPath(path)) return error.InvalidSandboxPath;
    let content = try session.readFile(path);
    if (start_line_opt == null && end_line_opt == null) {
        return try unsafe { allocator.dupe(u8, content) };
    }

    let start_line: usize = if (start_line_opt != null && start_line_opt.? > 0) start_line_opt.? else 1;
    let end_line: usize = if (end_line_opt != null) end_line_opt.? else 1000000;
    if (end_line < start_line) return try unsafe { allocator.dupe(u8, "") };

    let out = OwnedBytes.init(allocator);

    let line_no: usize = 1;
    let line_start: usize = 0;
    let i: usize = 0;
    while (i <= content.len) {
        if (i == content.len || content[i] == '\n') {
            if (line_no >= start_line && line_no <= end_line) {
                if (out.items.len > 0) try out.appendByte('\n');
                try out.appendSlice(content[line_start..i]);
            }
            line_no += 1;
            line_start = i + 1;
        }
        i += 1;
    }
    return try out.toOwnedSlice();
}

pub fn sandboxWriteFile(
    allocator: std.mem.Allocator,
    session: *SandboxSession,
    path: string,
    content: string,
    append_mode: bool
): !usize {
    if (!isSafeSandboxPath(path)) return error.InvalidSandboxPath;
    if (append_mode) {
        let existing_opt: ([]const u8)? = session.readFile(path) catch null;
        if (existing := existing_opt) {
            let combined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ existing, content });
            try session.writeFile(allocator, path, combined);
            return combined.len;
        }
    }
    let owned = try unsafe { allocator.dupe(u8, content) };
    try session.writeFile(allocator, path, owned);
    return owned.len;
}

pub fn sandboxListDir(
    allocator: std.mem.Allocator,
    session: *const SandboxSession,
    prefix: string
): ![]SandboxDirectoryEntry {
    return try session.listDir(allocator, prefix);
}

pub fn sandboxDeleteFile(session: *SandboxSession, path: string): !bool {
    if (!isSafeSandboxPath(path)) return error.InvalidSandboxPath;
    return session.deleteFile(path);
}

fn findSubstringColumn(haystack: string, needle: string): usize? {
    if (needle.len == 0 || needle.len > haystack.len) return null;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (strEq(haystack[i .. i + needle.len], needle)) return i;
        i += 1;
    }
    return null;
}

pub fn sandboxGrepFiles(
    allocator: std.mem.Allocator,
    session: *const SandboxSession,
    pattern: string,
    opts: SandboxGrepOptions
): ![]SandboxGrepMatch {
    if (pattern.len == 0) return [];
    let entries = try session.listDir(allocator, opts.path_prefix);
    defer { unsafe { allocator.free(entries); } }

    let needle_cmp = if (opts.case_sensitive) try unsafe { allocator.dupe(u8, pattern) } else try toLowerAlloc(allocator, pattern);
    defer { unsafe { allocator.free(needle_cmp); } }

    let matches = ManagedVec<SandboxGrepMatch>.init(allocator);

    for (entry of entries) {
        if (matches.items.len >= opts.max_matches) break;
        let content = session.readFile(entry.name) catch continue;
        let line_no: usize = 1;
        let line_start: usize = 0;
        let i: usize = 0;
        while (i <= content.len) {
            if (i == content.len || content[i] == '\n') {
                let line = content[line_start..i];
                let col_opt: usize? = null;
                if (opts.case_sensitive) {
                    col_opt = findSubstringColumn(line, needle_cmp);
                } else {
                    let line_l = try toLowerAlloc(allocator, line);
                    defer { unsafe { allocator.free(line_l); } }
                    col_opt = findSubstringColumn(line_l, needle_cmp);
                }
                if (col := col_opt) {
                    try matches.push(SandboxGrepMatch{
                        path: entry.name,
                        line_number: line_no,
                        column: col + 1,
                        line_text: line,
                    });
                    if (matches.items.len >= opts.max_matches) break;
                }
                line_no += 1;
                line_start = i + 1;
            }
            i += 1;
        }
    }
    return try matches.toOwnedSlice();
}

// ============================================================================
// Section 3: ISO-8601 Date/Time Calculator
// ============================================================================

pub enum Weekday {
    Sunday,
    Monday,
    Tuesday,
    Wednesday,
    Thursday,
    Friday,
    Saturday,
}

pub fn weekdayName(w: Weekday): string {
    switch (w) {
        .Sunday => return "Sunday",
        .Monday => return "Monday",
        .Tuesday => return "Tuesday",
        .Wednesday => return "Wednesday",
        .Thursday => return "Thursday",
        .Friday => return "Friday",
        .Saturday => return "Saturday",
    }
}

pub struct IsoDateTime {
    year: i32 = 1970,
    month: u8 = 1,
    day: u8 = 1,
    hour: u8 = 0,
    minute: u8 = 0,
    second: u8 = 0,
    millisecond: u16 = 0,
    tz_offset_minutes: i16 = 0,
}

pub fn isLeapYear(year: i32): bool {
    return (@mod(year, 4) == 0 && @mod(year, 100) != 0) || (@mod(year, 400) == 0);
}

pub fn daysInMonth(year: i32, month: u8): u8 {
    switch (month) {
        1, 3, 5, 7, 8, 10, 12 => return 31,
        4, 6, 9, 11 => return 30,
        2 => return if (isLeapYear(year)) 29 else 28,
        else => return 0,
    }
}

// Howard Hinnant's civil-from-days / days-from-civil algorithm (exact for all proleptic Gregorian dates)
pub fn daysFromCivil(year_in: i32, month: u8, day: u8): i64 {
    let y: i64 = @as(i64, year_in) - (if (month <= 2) @as(i64, 1) else @as(i64, 0));
    let era: i64 = @divFloor(if (y >= 0) y else y - 399, 400);
    let yoe: i64 = y - era * 400;
    let m: i64 = @as(i64, month);
    let d: i64 = @as(i64, day);
    let doy: i64 = @divFloor(153 * (m + (if (m > 2) @as(i64, -3) else @as(i64, 9))) + 2, 5) + d - 1;
    let doe: i64 = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

pub struct CivilDate {
    year: i32 = 1970,
    month: u8 = 1,
    day: u8 = 1,
}

pub fn civilFromDays(z_in: i64): CivilDate {
    let z = z_in + 719468;
    let era: i64 = @divFloor(if (z >= 0) z else z - 146096, 146097);
    let doe: i64 = z - era * 146097;
    let yoe: i64 = @divFloor(doe - @divFloor(doe, 1460) + @divFloor(doe, 36524) - @divFloor(doe, 146096), 365);
    let y: i64 = yoe + era * 400;
    let doy: i64 = doe - (365 * yoe + @divFloor(yoe, 4) - @divFloor(yoe, 100));
    let mp: i64 = @divFloor(5 * doy + 2, 153);
    let d: i64 = doy - @divFloor(153 * mp + 2, 5) + 1;
    let m: i64 = mp + (if (mp < 10) @as(i64, 3) else @as(i64, -9));
    let final_y: i64 = y + (if (m <= 2) @as(i64, 1) else @as(i64, 0));
    return CivilDate{
        year: @intCast(final_y),
        month: @intCast(m),
        day: @intCast(d),
    };
}

fn parseFixedDigits(s: string, pos: usize, count: usize): !u32 {
    if (pos + count > s.len) return error.InvalidIsoTimestamp;
    let val: u32 = 0;
    let i: usize = 0;
    while (i < count) {
        let c = s[pos + i];
        if (!isMathDigit(c)) return error.InvalidIsoTimestamp;
        val = val * 10 + @as(u32, c - '0');
        i += 1;
    }
    return val;
}

pub fn parseIsoTimestamp(raw: string): !IsoDateTime {
    let s = trimWhitespace(raw);
    if (s.len < 10) return error.InvalidIsoTimestamp;
    if (s[4] != '-' || s[7] != '-') return error.InvalidIsoTimestamp;

    let year_u = try parseFixedDigits(s, 0, 4);
    let month_u = try parseFixedDigits(s, 5, 2);
    let day_u = try parseFixedDigits(s, 8, 2);

    if (month_u < 1 || month_u > 12) return error.InvalidIsoDate;
    let year: i32 = @intCast(year_u);
    let month: u8 = @intCast(month_u);
    let max_d = daysInMonth(year, month);
    if (day_u < 1 || day_u > @as(u32, max_d)) return error.InvalidIsoDate;

    let dt = IsoDateTime{
        year: year,
        month: month,
        day: @intCast(day_u),
    };

    if (s.len == 10) return dt;
    if (s[10] != 'T' && s[10] != 't' && s[10] != ' ') return error.InvalidIsoTimestamp;
    if (s.len < 19 || s[13] != ':' || s[16] != ':') return error.InvalidIsoTimestamp;

    let hour_u = try parseFixedDigits(s, 11, 2);
    let min_u = try parseFixedDigits(s, 14, 2);
    let sec_u = try parseFixedDigits(s, 17, 2);
    if (hour_u > 23 || min_u > 59 || sec_u > 59) return error.InvalidIsoTime;
    dt.hour = @intCast(hour_u);
    dt.minute = @intCast(min_u);
    dt.second = @intCast(sec_u);

    let pos: usize = 19;
    // Optional fractional seconds (.sss)
    if (pos < s.len && s[pos] == '.') {
        pos += 1;
        let ms: u32 = 0;
        let digits: usize = 0;
        while (pos < s.len && isMathDigit(s[pos])) {
            if (digits < 3) {
                ms = ms * 10 + @as(u32, s[pos] - '0');
            }
            digits += 1;
            pos += 1;
        }
        if (digits == 0) return error.InvalidIsoTimestamp;
        while (digits < 3) {
            ms *= 10;
            digits += 1;
        }
        dt.millisecond = @intCast(ms);
    }

    // Optional timezone suffix: Z, +HH:MM, -HH:MM
    if (pos < s.len) {
        let tz_ch = s[pos];
        if (tz_ch == 'Z' || tz_ch == 'z') {
            dt.tz_offset_minutes = 0;
            pos += 1;
        } else if (tz_ch == '+' || tz_ch == '-') {
            let sign: i16 = if (tz_ch == '+') 1 else -1;
            if (pos + 6 != s.len || s[pos + 3] != ':') return error.InvalidIsoTimezone;
            let tzh = try parseFixedDigits(s, pos + 1, 2);
            let tzm = try parseFixedDigits(s, pos + 4, 2);
            if (tzh > 23 || tzm > 59) return error.InvalidIsoTimezone;
            dt.tz_offset_minutes = sign * @as(i16, @intCast(tzh * 60 + tzm));
            pos += 6;
        } else {
            return error.InvalidIsoTimezone;
        }
    }
    if (pos != s.len) return error.InvalidIsoTimestamp;
    return dt;
}

pub fn isoToUnixSeconds(dt: IsoDateTime): i64 {
    let days = daysFromCivil(dt.year, dt.month, dt.day);
    let local_sec = days * 86400 +
        @as(i64, dt.hour) * 3600 +
        @as(i64, dt.minute) * 60 +
        @as(i64, dt.second);
    return local_sec - @as(i64, dt.tz_offset_minutes) * 60;
}

pub fn unixSecondsToIso(epoch_sec: i64, tz_offset_minutes: i16): IsoDateTime {
    let shifted = epoch_sec + @as(i64, tz_offset_minutes) * 60;
    let days = @divFloor(shifted, 86400);
    let rem = shifted - days * 86400;
    let civil = civilFromDays(days);
    let h: u8 = @intCast(@divFloor(rem, 3600));
    let rem_m = rem - @as(i64, h) * 3600;
    let m: u8 = @intCast(@divFloor(rem_m, 60));
    let s: u8 = @intCast(rem_m - @as(i64, m) * 60);
    return IsoDateTime{
        year: civil.year,
        month: civil.month,
        day: civil.day,
        hour: h,
        minute: m,
        second: s,
        millisecond: 0,
        tz_offset_minutes: tz_offset_minutes,
    };
}

pub fn formatIsoTimestamp(allocator: std.mem.Allocator, dt: IsoDateTime): !string {
    let y_abs: u32 = if (dt.year >= 0) @intCast(dt.year) else @intCast(-dt.year);
    if (dt.tz_offset_minutes == 0) {
        if (dt.millisecond > 0) {
            return try std.fmt.allocPrint(
                allocator,
                "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z",
                .{ y_abs, dt.month, dt.day, dt.hour, dt.minute, dt.second, dt.millisecond }
            );
        }
        return try std.fmt.allocPrint(
            allocator,
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}Z",
            .{ y_abs, dt.month, dt.day, dt.hour, dt.minute, dt.second }
        );
    }

    let sign: u8 = if (dt.tz_offset_minutes >= 0) '+' else '-';
    let abs_tz: u16 = if (dt.tz_offset_minutes >= 0) @intCast(dt.tz_offset_minutes) else @intCast(-dt.tz_offset_minutes);
    let tzh: u16 = abs_tz / 60;
    let tzm: u16 = abs_tz % 60;
    if (dt.millisecond > 0) {
        return try std.fmt.allocPrint(
            allocator,
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}{c}{d:0>2}:{d:0>2}",
            .{ y_abs, dt.month, dt.day, dt.hour, dt.minute, dt.second, dt.millisecond, sign, tzh, tzm }
        );
    }
    return try std.fmt.allocPrint(
        allocator,
        "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}{c}{d:0>2}:{d:0>2}",
        .{ y_abs, dt.month, dt.day, dt.hour, dt.minute, dt.second, sign, tzh, tzm }
    );
}

pub fn addSeconds(dt: IsoDateTime, delta_seconds: i64): IsoDateTime {
    let epoch = isoToUnixSeconds(dt);
    let out = unixSecondsToIso(epoch + delta_seconds, dt.tz_offset_minutes);
    out.millisecond = dt.millisecond;
    return out;
}

pub fn diffSeconds(a: IsoDateTime, b: IsoDateTime): i64 {
    return isoToUnixSeconds(a) - isoToUnixSeconds(b);
}

pub fn dayOfWeek(dt: IsoDateTime): Weekday {
    // 1970-01-01 was Thursday (index 4 where Sunday=0)
    let days = daysFromCivil(dt.year, dt.month, dt.day);
    let wd: i64 = @mod(days + 4, 7);
    switch (wd) {
        0 => return .Sunday,
        1 => return .Monday,
        2 => return .Tuesday,
        3 => return .Wednesday,
        4 => return .Thursday,
        5 => return .Friday,
        else => return .Saturday,
    }
}

pub fn dayOfYear(dt: IsoDateTime): u16 {
    let jan1 = daysFromCivil(dt.year, 1, 1);
    let cur = daysFromCivil(dt.year, dt.month, dt.day);
    return @intCast(cur - jan1 + 1);
}

// ============================================================================
// Section 4: In-Memory Key-Value Scratchpad (ScratchpadStore)
// ============================================================================

pub struct ScratchpadEntry {
    key: string = "",
    value: string = "",
    created_at_ms: i64 = 0,
    updated_at_ms: i64 = 0,
    ttl_ms: i64 = 0,
    version: u64 = 1,

    pub fn isExpired(now_ms: i64): bool {
        return _.ttl_ms > 0 && (now_ms - _.updated_at_ms > _.ttl_ms);
    }
}

pub struct ScratchpadStore {
    entries: ManagedVec<ScratchpadEntry> = ManagedVec<ScratchpadEntry>.init(std.heap.page_allocator),
    max_entries: usize = 2048,

    pub static fn init(max_entries: usize): ScratchpadStore {
        return ScratchpadStore{
            max_entries: if (max_entries == 0) 2048 else max_entries,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: string, value: string, ttl_ms: i64): !u64 {
        let now = currentTimeMs();
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEq(_.entries.items[i].key, key)) {
                _.entries.items[i].value = try unsafe { allocator.dupe(u8, value) };
                _.entries.items[i].updated_at_ms = now;
                _.entries.items[i].ttl_ms = ttl_ms;
                _.entries.items[i].version += 1;
                return _.entries.items[i].version;
            }
            i += 1;
        }
        if (_.entries.items.len >= _.max_entries) {
            * = _.entries.orderedRemove(0);
        }
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(ScratchpadEntry{
            key: try unsafe { allocator.dupe(u8, key) },
            value: try unsafe { allocator.dupe(u8, value) },
            created_at_ms: now,
            updated_at_ms: now,
            ttl_ms: ttl_ms,
            version: 1,
        });
        return 1;
    }

    pub fn get(*_, key: string): string? {
        let now = currentTimeMs();
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEq(_.entries.items[i].key, key)) {
                if (_.entries.items[i].isExpired(now)) {
                    * = _.entries.orderedRemove(i);
                    return null;
                }
                return _.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn has(*_, key: string): bool {
        return _.get(key) != null;
    }

    pub fn delete(*_, key: string): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEq(_.entries.items[i].key, key)) {
                * = _.entries.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn list(*_, allocator: std.mem.Allocator, prefix: string): ![]string {
        let now = currentTimeMs();
        let out = ManagedVec<string>.init(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].isExpired(now)) {
                * = _.entries.orderedRemove(i);
                continue;
            }
            if (prefix.len == 0 || startsWith(_.entries.items[i].key, prefix)) {
                try out.push(_.entries.items[i].key);
            }
            i += 1;
        }
        return try out.toOwnedSlice();
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn exportJson(*_, allocator: std.mem.Allocator): !string {
        let now = currentTimeMs();
        let buf = OwnedBytes.init(allocator);
        try buf.appendByte('{');
        let first: bool = true;
        for (e of _.entries.items) {
            if (e.isExpired(now)) continue;
            if (!first) try buf.appendByte(',');
            first = false;
            try appendEscapedJsonOwned(&buf, e.key);
            try buf.appendByte(':');
            try appendEscapedJsonOwned(&buf, e.value);
        }
        try buf.appendByte('}');
        return try buf.toOwnedSlice();
    }
}

fn appendEscapedJsonOwned(buf: *OwnedBytes, s: string)! {
    try buf.appendByte('"');
    for (c of s) {
        switch (c) {
            '"' => try buf.appendSlice("\\\""),
            '\\' => try buf.appendSlice("\\\\"),
            '\n' => try buf.appendSlice("\\n"),
            '\r' => try buf.appendSlice("\\r"),
            '\t' => try buf.appendSlice("\\t"),
            0x08 => try buf.appendSlice("\\b"),
            0x0C => try buf.appendSlice("\\f"),
            else => {
                if (c < 0x20) {
                    try buf.appendFmt("\\u{x:0>4}", .{@as(u16, c)});
                } else {
                    try buf.appendByte(c);
                }
            },
        }
    }
    try buf.appendByte('"');
}

// ============================================================================
// Section 5: Sandbox Tool Context Registry & Tool Handlers
// ============================================================================

pub struct SandboxToolContext {
    session: (*SandboxSession)? = null,
    scratchpad: (*ScratchpadStore)? = null,
    in_use: bool = false,
}

const MAX_TOOL_CONTEXTS: usize = 64;
let g_tool_contexts: [MAX_TOOL_CONTEXTS]SandboxToolContext = std.mem.zeroes([MAX_TOOL_CONTEXTS]SandboxToolContext);

pub fn registerSandboxToolContext(
    session_opt: (*SandboxSession)?,
    scratchpad_opt: (*ScratchpadStore)?
): !usize {
    let i: usize = 1;
    while (i < MAX_TOOL_CONTEXTS) {
        if (!g_tool_contexts[i].in_use) {
            g_tool_contexts[i] = SandboxToolContext{
                session: session_opt,
                scratchpad: scratchpad_opt,
                in_use: true,
            };
            return i;
        }
        i += 1;
    }
    return error.ToolContextRegistryFull;
}

pub fn unregisterSandboxToolContext(ctx_id: usize) {
    if (ctx_id > 0 && ctx_id < MAX_TOOL_CONTEXTS) {
        g_tool_contexts[ctx_id] = SandboxToolContext{};
    }
}

fn getContextSession(ctx_id: usize): (*SandboxSession)? {
    if (ctx_id > 0 && ctx_id < MAX_TOOL_CONTEXTS && g_tool_contexts[ctx_id].in_use) {
        return g_tool_contexts[ctx_id].session;
    }
    return null;
}

fn getContextScratchpad(ctx_id: usize): (*ScratchpadStore)? {
    if (ctx_id > 0 && ctx_id < MAX_TOOL_CONTEXTS && g_tool_contexts[ctx_id].in_use) {
        return g_tool_contexts[ctx_id].scratchpad;
    }
    return null;
}

fn toolErrOutput(msg: string): ToolExecOutput {
    return ToolExecOutput{
        value: JSONValue.nil(),
        is_error: true,
        error_message: msg,
    };
}

fn execMathEvalTool(
    allocator: std.mem.Allocator,
    input: JSONValue,
    opts: ToolExecutionOptions
): !ToolExecOutput {
    * = opts;
    let expr = input.getStringField("expression") orelse return toolErrOutput("missing required string field 'expression'");
    let vars_list = ManagedVec<MathVar>.init(allocator);

    if (vars_val := input.getField("variables")) {
        if (entries := vars_val.asObject()) {
            for (e of entries) {
                if (num := e.value.asFloat()) {
                    try vars_list.push(MathVar{ name: e.key, value: num });
                }
            }
        }
    }

    let eval_res = evalMathExpression(allocator, expr, MathEvalOptions{
        variables: vars_list.items,
    }) catch {
        return toolErrOutput("failed to evaluate math expression");
    };

    let entries = try unsafe { allocator.alloc(JSONEntry, 3) };
    entries[0] = JSONEntry{ key: "value", value: JSONValue.fromFloat(eval_res.value) };
    entries[1] = JSONEntry{ key: "formatted", value: JSONValue.fromString(eval_res.formatted) };
    entries[2] = JSONEntry{ key: "is_integer", value: JSONValue.fromBool(eval_res.is_integer) };
    return ToolExecOutput{ value: JSONValue.fromObject(entries) };
}

fn execReadFileTool(
    allocator: std.mem.Allocator,
    input: JSONValue,
    opts: ToolExecutionOptions
): !ToolExecOutput {
    let sess = getContextSession(opts.ctx_id) orelse return toolErrOutput("no SandboxSession bound to tool context");
    let path = input.getStringField("path") orelse return toolErrOutput("missing required string field 'path'");
    let start_opt: usize? = null;
    let end_opt: usize? = null;
    if (sl := input.getIntField("start_line")) {
        if (sl > 0) start_opt = @intCast(sl);
    }
    if (el := input.getIntField("end_line")) {
        if (el > 0) end_opt = @intCast(el);
    }
    let content = sandboxReadFile(allocator, sess, path, start_opt, end_opt) catch {
        return toolErrOutput("failed to read sandbox file");
    };
    let entries = try unsafe { allocator.alloc(JSONEntry, 2) };
    entries[0] = JSONEntry{ key: "path", value: JSONValue.fromString(path) };
    entries[1] = JSONEntry{ key: "content", value: JSONValue.fromString(content) };
    return ToolExecOutput{ value: JSONValue.fromObject(entries) };
}

fn execWriteFileTool(
    allocator: std.mem.Allocator,
    input: JSONValue,
    opts: ToolExecutionOptions
): !ToolExecOutput {
    let sess = getContextSession(opts.ctx_id) orelse return toolErrOutput("no SandboxSession bound to tool context");
    let path = input.getStringField("path") orelse return toolErrOutput("missing required string field 'path'");
    let content = input.getStringField("content") orelse return toolErrOutput("missing required string field 'content'");
    let append_flag = input.getBoolField("append") orelse false;
    let written = sandboxWriteFile(allocator, sess, path, content, append_flag) catch {
        return toolErrOutput("failed to write sandbox file");
    };
    let entries = try unsafe { allocator.alloc(JSONEntry, 2) };
    entries[0] = JSONEntry{ key: "path", value: JSONValue.fromString(path) };
    entries[1] = JSONEntry{ key: "bytes_written", value: JSONValue.fromInt(@intCast(written)) };
    return ToolExecOutput{ value: JSONValue.fromObject(entries) };
}

fn execListDirTool(
    allocator: std.mem.Allocator,
    input: JSONValue,
    opts: ToolExecutionOptions
): !ToolExecOutput {
    let sess = getContextSession(opts.ctx_id) orelse return toolErrOutput("no SandboxSession bound to tool context");
    let prefix = input.getStringField("prefix") orelse "";
    let list = sandboxListDir(allocator, sess, prefix) catch {
        return toolErrOutput("failed to list sandbox directory");
    };
    defer { unsafe { allocator.free(list); } }
    let arr = try unsafe { allocator.alloc(JSONValue, list.len) };
    let i: usize = 0;
    while (i < list.len) {
        arr[i] = JSONValue.fromString(list[i].name);
        i += 1;
    }
    let entries = try unsafe { allocator.alloc(JSONEntry, 2) };
    entries[0] = JSONEntry{ key: "count", value: JSONValue.fromInt(@intCast(list.len)) };
    entries[1] = JSONEntry{ key: "files", value: JSONValue.fromArray(arr) };
    return ToolExecOutput{ value: JSONValue.fromObject(entries) };
}

fn execGrepFilesTool(
    allocator: std.mem.Allocator,
    input: JSONValue,
    opts: ToolExecutionOptions
): !ToolExecOutput {
    let sess = getContextSession(opts.ctx_id) orelse return toolErrOutput("no SandboxSession bound to tool context");
    let pattern = input.getStringField("pattern") orelse return toolErrOutput("missing required string field 'pattern'");
    let prefix = input.getStringField("prefix") orelse "";
    let case_sens = input.getBoolField("case_sensitive") orelse true;
    let hits = sandboxGrepFiles(allocator, sess, pattern, SandboxGrepOptions{
        case_sensitive: case_sens,
        path_prefix: prefix,
    }) catch {
        return toolErrOutput("failed to search sandbox files");
    };
    defer { unsafe { allocator.free(hits); } }

    let arr = try unsafe { allocator.alloc(JSONValue, hits.len) };
    let i: usize = 0;
    while (i < hits.len) {
        let obj = try unsafe { allocator.alloc(JSONEntry, 4) };
        obj[0] = JSONEntry{ key: "path", value: JSONValue.fromString(hits[i].path) };
        obj[1] = JSONEntry{ key: "line", value: JSONValue.fromInt(@intCast(hits[i].line_number)) };
        obj[2] = JSONEntry{ key: "column", value: JSONValue.fromInt(@intCast(hits[i].column)) };
        obj[3] = JSONEntry{ key: "text", value: JSONValue.fromString(hits[i].line_text) };
        arr[i] = JSONValue.fromObject(obj);
        i += 1;
    }
    let entries = try unsafe { allocator.alloc(JSONEntry, 2) };
    entries[0] = JSONEntry{ key: "match_count", value: JSONValue.fromInt(@intCast(hits.len)) };
    entries[1] = JSONEntry{ key: "matches", value: JSONValue.fromArray(arr) };
    return ToolExecOutput{ value: JSONValue.fromObject(entries) };
}

fn execDeleteFileTool(
    allocator: std.mem.Allocator,
    input: JSONValue,
    opts: ToolExecutionOptions
): !ToolExecOutput {
    let sess = getContextSession(opts.ctx_id) orelse return toolErrOutput("no SandboxSession bound to tool context");
    let path = input.getStringField("path") orelse return toolErrOutput("missing required string field 'path'");
    let deleted = sandboxDeleteFile(sess, path) catch {
        return toolErrOutput("invalid sandbox path");
    };
    let entries = try unsafe { allocator.alloc(JSONEntry, 2) };
    entries[0] = JSONEntry{ key: "path", value: JSONValue.fromString(path) };
    entries[1] = JSONEntry{ key: "deleted", value: JSONValue.fromBool(deleted) };
    return ToolExecOutput{ value: JSONValue.fromObject(entries) };
}

fn execDateTimeTool(
    allocator: std.mem.Allocator,
    input: JSONValue,
    opts: ToolExecutionOptions
): !ToolExecOutput {
    * = opts;
    let op = input.getStringField("operation") orelse "parse";
    let ts = input.getStringField("timestamp") orelse return toolErrOutput("missing required string field 'timestamp'");
    let dt = parseIsoTimestamp(ts) catch return toolErrOutput("invalid ISO-8601 timestamp");

    if (eqlIgnoreCase(op, "add_seconds")) {
        let delta = input.getIntField("seconds") orelse 0;
        let updated = addSeconds(dt, delta);
        let formatted = try formatIsoTimestamp(allocator, updated);
        let entries = try unsafe { allocator.alloc(JSONEntry, 3) };
        entries[0] = JSONEntry{ key: "timestamp", value: JSONValue.fromString(formatted) };
        entries[1] = JSONEntry{ key: "unix_seconds", value: JSONValue.fromInt(isoToUnixSeconds(updated)) };
        entries[2] = JSONEntry{ key: "day_of_week", value: JSONValue.fromString(weekdayName(dayOfWeek(updated))) };
        return ToolExecOutput{ value: JSONValue.fromObject(entries) };
    }
    if (eqlIgnoreCase(op, "diff_seconds")) {
        let other_ts = input.getStringField("other_timestamp") orelse return toolErrOutput("missing 'other_timestamp'");
        let other_dt = parseIsoTimestamp(other_ts) catch return toolErrOutput("invalid 'other_timestamp'");
        let delta = diffSeconds(dt, other_dt);
        let entries = try unsafe { allocator.alloc(JSONEntry, 1) };
        entries[0] = JSONEntry{ key: "diff_seconds", value: JSONValue.fromInt(delta) };
        return ToolExecOutput{ value: JSONValue.fromObject(entries) };
    }
    let formatted = try formatIsoTimestamp(allocator, dt);
    let entries = try unsafe { allocator.alloc(JSONEntry, 4) };
    entries[0] = JSONEntry{ key: "timestamp", value: JSONValue.fromString(formatted) };
    entries[1] = JSONEntry{ key: "unix_seconds", value: JSONValue.fromInt(isoToUnixSeconds(dt)) };
    entries[2] = JSONEntry{ key: "day_of_week", value: JSONValue.fromString(weekdayName(dayOfWeek(dt))) };
    entries[3] = JSONEntry{ key: "day_of_year", value: JSONValue.fromInt(@intCast(dayOfYear(dt))) };
    return ToolExecOutput{ value: JSONValue.fromObject(entries) };
}

fn execScratchpadTool(
    allocator: std.mem.Allocator,
    input: JSONValue,
    opts: ToolExecutionOptions
): !ToolExecOutput {
    let store = getContextScratchpad(opts.ctx_id) orelse return toolErrOutput("no ScratchpadStore bound to tool context");
    let action = input.getStringField("action") orelse "get";

    if (eqlIgnoreCase(action, "set")) {
        let key = input.getStringField("key") orelse return toolErrOutput("missing 'key'");
        let val = input.getStringField("value") orelse return toolErrOutput("missing 'value'");
        let ttl = input.getIntField("ttl_ms") orelse 0;
        let ver = try store.set(allocator, key, val, ttl);
        let entries = try unsafe { allocator.alloc(JSONEntry, 2) };
        entries[0] = JSONEntry{ key: "key", value: JSONValue.fromString(key) };
        entries[1] = JSONEntry{ key: "version", value: JSONValue.fromInt(@intCast(ver)) };
        return ToolExecOutput{ value: JSONValue.fromObject(entries) };
    }
    if (eqlIgnoreCase(action, "get")) {
        let key = input.getStringField("key") orelse return toolErrOutput("missing 'key'");
        let val_opt = store.get(key);
        let entries = try unsafe { allocator.alloc(JSONEntry, 2) };
        entries[0] = JSONEntry{ key: "found", value: JSONValue.fromBool(val_opt != null) };
        entries[1] = JSONEntry{
            key: "value",
            value: if (val_opt != null) JSONValue.fromString(val_opt.?) else JSONValue.nil(),
        };
        return ToolExecOutput{ value: JSONValue.fromObject(entries) };
    }
    if (eqlIgnoreCase(action, "delete")) {
        let key = input.getStringField("key") orelse return toolErrOutput("missing 'key'");
        let ok = store.delete(key);
        let entries = try unsafe { allocator.alloc(JSONEntry, 1) };
        entries[0] = JSONEntry{ key: "deleted", value: JSONValue.fromBool(ok) };
        return ToolExecOutput{ value: JSONValue.fromObject(entries) };
    }
    if (eqlIgnoreCase(action, "clear")) {
        store.clear();
        let entries = try unsafe { allocator.alloc(JSONEntry, 1) };
        entries[0] = JSONEntry{ key: "cleared", value: JSONValue.fromBool(true) };
        return ToolExecOutput{ value: JSONValue.fromObject(entries) };
    }
    if (eqlIgnoreCase(action, "list")) {
        let prefix = input.getStringField("prefix") orelse "";
        let keys = try store.list(allocator, prefix);
        defer { unsafe { allocator.free(keys); } }
        let arr = try unsafe { allocator.alloc(JSONValue, keys.len) };
        let i: usize = 0;
        while (i < keys.len) {
            arr[i] = JSONValue.fromString(keys[i]);
            i += 1;
        }
        let entries = try unsafe { allocator.alloc(JSONEntry, 2) };
        entries[0] = JSONEntry{ key: "count", value: JSONValue.fromInt(@intCast(keys.len)) };
        entries[1] = JSONEntry{ key: "keys", value: JSONValue.fromArray(arr) };
        return ToolExecOutput{ value: JSONValue.fromObject(entries) };
    }
    return toolErrOutput("unsupported scratchpad action");
}

// ============================================================================
// Section 6: Built-In Sandbox Tool Factory
// ============================================================================

const MATH_PROPS: []const SchemaProperty = [
    SchemaProperty{ name: "expression", schema: stringSchema("Arithmetic expression to evaluate") },
];
const MATH_REQ: []const string = ["expression"];

const READ_FILE_PROPS: []const SchemaProperty = [
    SchemaProperty{ name: "path", schema: stringSchema("Virtual sandbox file path") },
    SchemaProperty{ name: "start_line", schema: integerSchema("Optional 1-based start line") },
    SchemaProperty{ name: "end_line", schema: integerSchema("Optional 1-based end line") },
];
const READ_FILE_REQ: []const string = ["path"];

const WRITE_FILE_PROPS: []const SchemaProperty = [
    SchemaProperty{ name: "path", schema: stringSchema("Virtual sandbox file path") },
    SchemaProperty{ name: "content", schema: stringSchema("File content to write") },
    SchemaProperty{ name: "append", schema: booleanSchema("Append instead of overwrite") },
];
const WRITE_FILE_REQ: []const string = ["path", "content"];

const LIST_DIR_PROPS: []const SchemaProperty = [
    SchemaProperty{ name: "prefix", schema: stringSchema("Optional directory prefix filter") },
];

const GREP_FILES_PROPS: []const SchemaProperty = [
    SchemaProperty{ name: "pattern", schema: stringSchema("Substring pattern to search for") },
    SchemaProperty{ name: "prefix", schema: stringSchema("Optional path prefix filter") },
    SchemaProperty{ name: "case_sensitive", schema: booleanSchema("Case-sensitive search") },
];
const GREP_FILES_REQ: []const string = ["pattern"];

const DELETE_FILE_PROPS: []const SchemaProperty = [
    SchemaProperty{ name: "path", schema: stringSchema("Virtual sandbox file path to delete") },
];
const DELETE_FILE_REQ: []const string = ["path"];

const DATETIME_PROPS: []const SchemaProperty = [
    SchemaProperty{ name: "operation", schema: stringSchema("parse | add_seconds | diff_seconds") },
    SchemaProperty{ name: "timestamp", schema: stringSchema("ISO-8601 timestamp") },
    SchemaProperty{ name: "other_timestamp", schema: stringSchema("Second ISO-8601 timestamp for diff_seconds") },
    SchemaProperty{ name: "seconds", schema: integerSchema("Seconds delta for add_seconds") },
];
const DATETIME_REQ: []const string = ["timestamp"];

const SCRATCHPAD_PROPS: []const SchemaProperty = [
    SchemaProperty{ name: "action", schema: stringSchema("get | set | delete | list | clear") },
    SchemaProperty{ name: "key", schema: stringSchema("Scratchpad entry key") },
    SchemaProperty{ name: "value", schema: stringSchema("Scratchpad entry value") },
    SchemaProperty{ name: "prefix", schema: stringSchema("Key prefix for list") },
    SchemaProperty{ name: "ttl_ms", schema: integerSchema("Optional TTL in milliseconds") },
];
const SCRATCHPAD_REQ: []const string = ["action"];

pub fn registerBuiltInSandboxToolsWithContext(
    allocator: std.mem.Allocator,
    tool_set: *ToolSet,
    ctx_id: usize
): !void {
    try tool_set.add(allocator, ToolDefinition{
        name: "eval_math",
        description: "Evaluate safe mathematical expressions with functions and variables",
        input_schema: jsonSchema(objectSchema(MATH_PROPS, MATH_REQ, "Math expression input")),
        execute: execMathEvalTool,
        ctx_id: ctx_id,
    });
    try tool_set.add(allocator, ToolDefinition{
        name: "read_file",
        description: "Read a file or line range from the virtual sandbox filesystem",
        input_schema: jsonSchema(objectSchema(READ_FILE_PROPS, READ_FILE_REQ, "Read file input")),
        execute: execReadFileTool,
        ctx_id: ctx_id,
    });
    try tool_set.add(allocator, ToolDefinition{
        name: "write_file",
        description: "Write or append text to a file in the virtual sandbox filesystem",
        input_schema: jsonSchema(objectSchema(WRITE_FILE_PROPS, WRITE_FILE_REQ, "Write file input")),
        execute: execWriteFileTool,
        ctx_id: ctx_id,
    });
    try tool_set.add(allocator, ToolDefinition{
        name: "list_dir",
        description: "List files in the virtual sandbox filesystem",
        input_schema: jsonSchema(objectSchema(LIST_DIR_PROPS, [], "List directory input")),
        execute: execListDirTool,
        ctx_id: ctx_id,
    });
    try tool_set.add(allocator, ToolDefinition{
        name: "grep_files",
        description: "Search virtual sandbox files for matching text lines",
        input_schema: jsonSchema(objectSchema(GREP_FILES_PROPS, GREP_FILES_REQ, "Grep files input")),
        execute: execGrepFilesTool,
        ctx_id: ctx_id,
    });
    try tool_set.add(allocator, ToolDefinition{
        name: "delete_file",
        description: "Delete a file from the virtual sandbox filesystem",
        input_schema: jsonSchema(objectSchema(DELETE_FILE_PROPS, DELETE_FILE_REQ, "Delete file input")),
        execute: execDeleteFileTool,
        ctx_id: ctx_id,
    });
    try tool_set.add(allocator, ToolDefinition{
        name: "datetime_calc",
        description: "Parse, format, shift, and diff ISO-8601 timestamps",
        input_schema: jsonSchema(objectSchema(DATETIME_PROPS, DATETIME_REQ, "Date/time input")),
        execute: execDateTimeTool,
        ctx_id: ctx_id,
    });
    try tool_set.add(allocator, ToolDefinition{
        name: "scratchpad",
        description: "Read, write, list, delete, or clear key-value entries in agent scratchpad memory",
        input_schema: jsonSchema(objectSchema(SCRATCHPAD_PROPS, SCRATCHPAD_REQ, "Scratchpad input")),
        execute: execScratchpadTool,
        ctx_id: ctx_id,
    });
}

pub fn registerBuiltInSandboxTools(
    allocator: std.mem.Allocator,
    tool_set: *ToolSet
): !void {
    try registerBuiltInSandboxToolsWithContext(allocator, tool_set, 0);
}
