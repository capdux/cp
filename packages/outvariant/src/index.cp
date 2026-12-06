// Source: npm/outvariant@1.4.3 (https://github.com/open-draft/outvariant, MIT) | Upstream LOC: 91 -> CP LOC: 409 (449.5%)

const std = @import("std");

/// Number of internal stack frames stripped from `InvariantError.stack`
/// (1:1 mirror of `STACK_FRAMES_TO_IGNORE = 2`).
pub const STACK_FRAMES_TO_IGNORE: usize = 2;

/// Default error name assigned to `InvariantError` instances.
pub const INVARIANT_ERROR_NAME: []const u8 = "Invariant Violation";

/// Error set returned by `outvariant` invariant assertions.
pub const OutvariantError = error{
    InvariantViolation,
    CustomError,
    OutOfMemory,
};

/// A positional argument value passed to `format`, `InvariantError`, or `invariant`.
pub const Positional = union(enum) {
    str: []const u8,
    int: i64,
    float: f64,
    boolean: bool,
    null_val: void,
    undefined_val: void,
    /// Pre-serialized JSON representation (e.g. `{"a":1}` or `[1,2]`).
    json: []const u8,
    /// Raw string fallback used when `%o` encounters `{}` / `[]` / `[object ...]`.
    object: struct {
        json_repr: []const u8,
        raw_repr: []const u8,
    },

    /// Convenience constructor for a string positional.
    pub static fn fromStr(s: []const u8): Positional {
        return Positional{ .str = s };
    }

    /// Convenience constructor for an integer positional.
    pub static fn fromInt(n: i64): Positional {
        return Positional{ .int = n };
    }

    /// Convenience constructor for a floating-point positional.
    pub static fn fromFloat(f: f64): Positional {
        return Positional{ .float = f };
    }

    /// Convenience constructor for a boolean positional.
    pub static fn fromBool(b: bool): Positional {
        return Positional{ .boolean = b };
    }

    /// Convenience constructor for a JSON object/array positional.
    pub static fn fromJson(json_str: []const u8): Positional {
        return Positional{ .json = json_str };
    }

    /// Convenience constructor for an object positional with both JSON and raw fallback.
    pub static fn fromObject(json_repr: []const u8, raw_repr: []const u8): Positional {
        return Positional{
            .object = .{
                .json_repr = json_repr,
                .raw_repr = raw_repr,
            },
        };
    }
};

fn isObjectTagString(s: []const u8): bool {
    if (s.len < 10) return false;
    return std.mem.startsWith(u8, s, "[object ") && s[s.len - 1] == ']';
}

fn formatJsonString(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '"');
    for (ch of s) {
        switch (ch) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            else => try out.append(allocator, ch),
        }
    }
    try out.append(allocator, '"');
    return out.toOwnedSlice(allocator);
}

fn positionalAsString(allocator: std.mem.Allocator, positional: Positional): ![]u8 {
    return switch (positional) {
        .str => |s| allocator.dupe(u8, s),
        .int => |n| std.fmt.allocPrint(allocator, "{d}", .{n}),
        .float => |f| if (std.math.isNan(f)) allocator.dupe(u8, "NaN") else std.fmt.allocPrint(allocator, "{d}", .{f}),
        .boolean => |b| allocator.dupe(u8, if (b) "true" else "false"),
        .null_val => allocator.dupe(u8, "null"),
        .undefined_val => allocator.dupe(u8, "undefined"),
        .json => |j| allocator.dupe(u8, j),
        .object => |o| allocator.dupe(u8, o.raw_repr),
    };
}

fn positionalAsNumber(allocator: std.mem.Allocator, positional: Positional): ![]u8 {
    return switch (positional) {
        .int => |n| std.fmt.allocPrint(allocator, "{d}", .{n}),
        .float => |f| if (std.math.isNan(f)) allocator.dupe(u8, "NaN") else std.fmt.allocPrint(allocator, "{d}", .{f}),
        .boolean => |b| allocator.dupe(u8, if (b) "1" else "0"),
        .null_val => allocator.dupe(u8, "0"),
        .undefined_val => allocator.dupe(u8, "NaN"),
        .str => |s| {
            let trimmed = std.mem.trim(u8, s, " \t\r\n");
            if (trimmed.len == 0) return allocator.dupe(u8, "0");
            const iv: i64? = std.fmt.parseInt(i64, trimmed, 10) catch null;
            if (v := iv) {
                return std.fmt.allocPrint(allocator, "{d}", .{v});
            }
            const fv: f64? = std.fmt.parseFloat(f64, trimmed) catch null;
            if (v := fv) {
                if (std.math.isNan(v)) return allocator.dupe(u8, "NaN");
                return std.fmt.allocPrint(allocator, "{d}", .{v});
            }
            return allocator.dupe(u8, "NaN");
        },
        .json, .object => allocator.dupe(u8, "NaN"),
    };
}

fn positionalAsJson(allocator: std.mem.Allocator, positional: Positional): ![]u8 {
    return switch (positional) {
        .str => |s| formatJsonString(allocator, s),
        .int => |n| std.fmt.allocPrint(allocator, "{d}", .{n}),
        .float => |f| if (std.math.isNan(f) || std.math.isInf(f)) allocator.dupe(u8, "null") else std.fmt.allocPrint(allocator, "{d}", .{f}),
        .boolean => |b| allocator.dupe(u8, if (b) "true" else "false"),
        .null_val => allocator.dupe(u8, "null"),
        .undefined_val => allocator.dupe(u8, "undefined"),
        .json => |j| allocator.dupe(u8, j),
        .object => |o| allocator.dupe(u8, o.json_repr),
    };
}

/// Serializes a single positional according to its printf-style flag (`s`, `d`, `i`, `j`, `o`).
/// 1:1 mirror of `serializePositional(positional, flag)`.
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn serializePositional(allocator: std.mem.Allocator, positional: Positional, flag: u8): ![]u8 {
    return switch (flag) {
        's' => positionalAsString(allocator, positional),
        'd', 'i' => positionalAsNumber(allocator, positional),
        'j' => positionalAsJson(allocator, positional),
        'o' => switch (positional) {
            .str => |s| allocator.dupe(u8, s),
            .object => |o| {
                if (std.mem.eql(u8, o.json_repr, "{}") ||
                    std.mem.eql(u8, o.json_repr, "[]") ||
                    isObjectTagString(o.json_repr))
                {
                    return allocator.dupe(u8, o.raw_repr);
                }
                return allocator.dupe(u8, o.json_repr);
            },
            else => {
                let json = try positionalAsJson(allocator, positional);
                if (std.mem.eql(u8, json, "{}") ||
                    std.mem.eql(u8, json, "[]") ||
                    isObjectTagString(json))
                {
                    allocator.free(json);
                    return positionalAsString(allocator, positional);
                }
                return json;
            },
        },
        else => positionalAsString(allocator, positional),
    };
}

fn isPositionalFlag(ch: u8): bool {
    return ch == 's' || ch == 'd' || ch == 'i' || ch == 'j' || ch == 'o';
}

/// Formats `message` with printf-like positional placeholders (`%s`, `%d`, `%i`, `%j`, `%o`),
/// respecting escaped `%%` sequences and appending unconsumed positionals separated by spaces.
/// 1:1 mirror of `format(message, ...positionals)`.
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn format(allocator: std.mem.Allocator, message: []const u8, positionals: []const Positional): ![]u8 {
    if (positionals.len == 0) {
        return allocator.dupe(u8, message);
    }

    let stage1 = std.ArrayList(u8).empty;
    defer stage1.deinit(allocator);

    let positional_index: usize = 0;
    let i: usize = 0;
    while (i < message.len) {
        // Match /(%?)(%([sdijo]))/g
        if (message[i] == '%') {
            // Escaped: %%[sdijo]
            if (i + 2 < message.len && message[i + 1] == '%' && isPositionalFlag(message[i + 2])) {
                try stage1.appendSlice(allocator, message[i .. i + 3]);
                i += 3;
                continue;
            }
            // Unescaped: %[sdijo]
            if (i + 1 < message.len && isPositionalFlag(message[i + 1])) {
                let pos = if (positional_index < positionals.len)
                    positionals[positional_index]
                else
                    Positional{ .undefined_val = {} };
                let serialized = try serializePositional(allocator, pos, message[i + 1]);
                defer allocator.free(serialized);
                try stage1.appendSlice(allocator, serialized);
                positional_index += 1;
                i += 2;
                continue;
            }
        }
        try stage1.append(allocator, message[i]);
        i += 1;
    }

    if (positional_index < positionals.len) {
        let j = positional_index;
        while (j < positionals.len) {
            try stage1.append(allocator, ' ');
            let s = try positionalAsString(allocator, positionals[j]);
            defer allocator.free(s);
            try stage1.appendSlice(allocator, s);
            j += 1;
        }
    }

    // Replace /%{2,2}/g with "%"
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let k: usize = 0;
    let raw = stage1.items;
    while (k < raw.len) {
        if (k + 1 < raw.len && raw[k] == '%' && raw[k + 1] == '%') {
            try out.append(allocator, '%');
            k += 2;
        } else {
            try out.append(allocator, raw[k]);
            k += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Removes internal `outvariant` stack frames (`STACK_FRAMES_TO_IGNORE` lines after the header)
/// from a stack trace string (1:1 mirror of `cleanErrorStack`).
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn cleanErrorStack(allocator: std.mem.Allocator, stack: []const u8): ![]u8 {
    if (stack.len == 0) return allocator.dupe(u8, "");

    let lines = std.ArrayList([]const u8).empty;
    defer lines.deinit(allocator);

    let iter = std.mem.splitScalar(u8, stack, '\n');
    while (line := iter.next()) {
        try lines.append(allocator, line);
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let first = true;
    let idx: usize = 0;
    for (line of lines.items) {
        // splice(1, STACK_FRAMES_TO_IGNORE) skips indices 1..1+STACK_FRAMES_TO_IGNORE
        if (idx >= 1 && idx < 1 + STACK_FRAMES_TO_IGNORE) {
            idx += 1;
            continue;
        }
        if (!first) {
            try out.append(allocator, '\n');
        }
        try out.appendSlice(allocator, line);
        first = false;
        idx += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Structured error produced by `invariant` when a predicate fails
/// (1:1 mirror of `class InvariantError extends Error`).
pub struct InvariantError {
    pub allocator: std.mem.Allocator,
    pub name: []const u8,
    pub message: []u8,
    pub stack: ([]u8)? = null,

    /// Constructs a new `InvariantError` with formatted message and optional cleaned stack.
    pub static fn init(
        allocator: std.mem.Allocator,
        message: []const u8,
        positionals: []const Positional,
    ): !InvariantError {
        let formatted = try format(allocator, message, positionals);
        return InvariantError{
            .allocator = allocator,
            .name = INVARIANT_ERROR_NAME,
            .message = formatted,
            .stack = null,
        };
    }

    /// Constructs a new `InvariantError` and cleans the supplied raw stack trace.
    pub static fn initWithStack(
        allocator: std.mem.Allocator,
        message: []const u8,
        positionals: []const Positional,
        raw_stack: []const u8,
    ): !InvariantError {
        let formatted = try format(allocator, message, positionals);
        errdefer allocator.free(formatted);
        let cleaned = try cleanErrorStack(allocator, raw_stack);
        return InvariantError{
            .allocator = allocator,
            .name = INVARIANT_ERROR_NAME,
            .message = formatted,
            .stack = cleaned,
        };
    }

    /// Frees the owned message and stack buffers.
    pub fn deinit(*_) {
        _.allocator.free(_.message);
        if (s := _.stack) {
            _.allocator.free(s);
            _.stack = null;
        }
    }
}

/// Custom error struct returned by `invariantAs` (mirror of `CustomError` / `invariant.as`).
pub struct CustomInvariantError {
    pub allocator: std.mem.Allocator,
    pub name: []const u8,
    pub message: []u8,

    pub fn deinit(*_) {
        _.allocator.free(_.message);
    }
}

/// Result of `invariantCheck`: `null` when predicate holds, or an owned `InvariantError` on violation.
pub fn invariantCheck(
    allocator: std.mem.Allocator,
    predicate: bool,
    message: []const u8,
    positionals: []const Positional,
): !InvariantError? {
    if (!predicate) {
        return try InvariantError.init(allocator, message, positionals);
    }
    return null;
}

/// Asserts that `predicate` is true, returning `OutvariantError.InvariantViolation` if false.
/// When `out_err` is provided and `predicate` is false, populates it with the formatted `InvariantError`.
/// 1:1 mirror of `invariant(predicate, message, ...positionals)`.
pub fn invariant(
    allocator: std.mem.Allocator,
    predicate: bool,
    message: []const u8,
    positionals: []const Positional,
    out_err: (*InvariantError?)?,
): OutvariantError!void {
    if (!predicate) {
        if (slot := out_err) {
            slot.* = try InvariantError.init(allocator, message, positionals);
        }
        return OutvariantError.InvariantViolation;
    }
}

/// Custom error factory function signature for `invariantAs` (mirror of `CustomErrorFactory`).
pub type CustomErrorFactory = *const fn (std.mem.Allocator, []const u8) anyerror!CustomInvariantError;

/// Asserts that `predicate` is true; if false, formats the message and invokes `factory`
/// to construct a custom error (1:1 mirror of `invariant.as(ErrorConstructor, predicate, message, ...positionals)`).
pub fn invariantAs(
    allocator: std.mem.Allocator,
    factory: CustomErrorFactory,
    predicate: bool,
    message: []const u8,
    positionals: []const Positional,
    out_err: (*CustomInvariantError?)?,
): anyerror!void {
    if (!predicate) {
        let formatted = if (positionals.len == 0)
            try allocator.dupe(u8, message)
        else
            try format(allocator, message, positionals);
        defer allocator.free(formatted);
        let custom_err = try factory(allocator, formatted);
        if (slot := out_err) {
            slot.* = custom_err;
        } else {
            let mut_err = custom_err;
            mut_err.deinit();
        }
        return OutvariantError.CustomError;
    }
}
