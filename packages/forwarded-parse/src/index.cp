// Source: npm/forwarded-parse@2.2.0 (https://github.com/lpinca/forwarded-parse, MIT) | Upstream LOC: 258 -> CP LOC: 412 (159.7%)
//
// 1:1 pure CP port of forwarded-parse@2.2.0 (https://github.com/lpinca/forwarded-parse).
// Parses the HTTP `Forwarded` header field value (RFC 7239) into a list of parameter maps.

const std = @import("std");

// ============================================================================
// lib/ascii.js — RFC 7230 section 3.2.6 character classification
// ============================================================================

/// Check if a character is a delimiter as defined in section 3.2.6 of RFC 7230.
pub fn isDelimiter(code: u8): bool {
    return code == 0x22 || // '"'
        code == 0x28 || // '('
        code == 0x29 || // ')'
        code == 0x2C || // ','
        code == 0x2F || // '/'
        (code >= 0x3A && code <= 0x40) || // ':', ';', '<', '=', '>', '?', '@'
        (code >= 0x5B && code <= 0x5D) || // '[', '\', ']'
        code == 0x7B || // '{'
        code == 0x7D; // '}'
}

/// Check if a character is allowed in a token as defined in section 3.2.6 of RFC 7230.
pub fn isTokenChar(code: u8): bool {
    return code == 0x21 || // '!'
        (code >= 0x23 && code <= 0x27) || // '#', '$', '%', '&', '\''
        code == 0x2A || // '*'
        code == 0x2B || // '+'
        code == 0x2D || // '-'
        code == 0x2E || // '.'
        (code >= 0x30 && code <= 0x39) || // 0-9
        (code >= 0x41 && code <= 0x5A) || // A-Z
        (code >= 0x5E && code <= 0x7A) || // '^', '_', '`', a-z
        code == 0x7C || // '|'
        code == 0x7E; // '~'
}

/// Check if a character is a printable ASCII character (%x20-7E).
pub fn isPrint(code: u8): bool {
    return code >= 0x20 && code <= 0x7E;
}

/// Check if a character is an extended ASCII character (%x80-FF).
pub fn isExtended(code: u8): bool {
    return code >= 0x80 && code <= 0xFF;
}

// ============================================================================
// lib/error.js — ParseError representation
// ============================================================================

/// Error set returned by `parse`.
pub const ParseErr = error{
    UnexpectedCharacter,
    UnexpectedEndOfInput,
    OutOfMemory,
};

/// Detailed error object mirroring `ParseError(message, input)`.
pub struct ParseError {
    name: []const u8,
    message: []u8,
    input: []u8,

    pub static fn init(allocator: std.mem.Allocator, message: []const u8, input: []const u8) -> !ParseError {
        const msgCopy = try allocator.dupe(u8, message);
        errdefer allocator.free(msgCopy);
        const inputCopy = try allocator.dupe(u8, input);
        return ParseError{
            .name = "ParseError",
            .message = msgCopy,
            .input = inputCopy,
        };
    }

    pub fn deinit(allocator: std.mem.Allocator) {
        allocator.free(_.message);
        allocator.free(_.input);
    }
}

// ============================================================================
// Result data structures
// ============================================================================

/// A single `key=value` parameter inside a `Forwarded` element.
pub struct ForwardedParam {
    key: []u8,
    value: []u8,

    pub fn deinit(allocator: std.mem.Allocator) {
        allocator.free(_.key);
        allocator.free(_.value);
    }
}

/// One forwarded-element (comma-separated entry in the `Forwarded` header).
/// Duplicate parameter names overwrite the previous value (matching JS object semantics).
pub struct ForwardedElement {
    params: std.ArrayList(ForwardedParam),

    pub static fn init(): ForwardedElement {
        return ForwardedElement{
            .params = std.ArrayList(ForwardedParam).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.params.items) {
            p.deinit(allocator);
        }
        _.params.deinit(allocator);
    }

    /// Set or overwrite a parameter value by lowercase key.
    pub fn setParam(*_, allocator: std.mem.Allocator, key: []u8, val: []u8) -> !void {
        let idx: usize = 0;
        while (idx < _.params.items.len) : (idx += 1) {
            if (std.mem.eql(u8, _.params.items[idx].key, key)) {
                allocator.free(_.params.items[idx].value);
                allocator.free(key);
                _.params.items[idx].value = val;
                return;
            }
        }
        try _.params.append(allocator, ForwardedParam{
            .key = key,
            .value = val,
        });
    }

    /// Look up a parameter by lowercase name (e.g. `"for"`, `"by"`, `"host"`, `"proto"`).
    pub fn get(key: []const u8): ([]const u8)? {
        for (p of _.params.items) {
            if (std.mem.eql(u8, p.key, key)) {
                return p.value;
            }
        }
        return null;
    }

    /// Number of distinct parameters in this element.
    pub fn len(): usize {
        return _.params.items.len;
    }
}

/// Owned list of `ForwardedElement` returned by `parse`.
pub struct ForwardedList {
    items: []ForwardedElement,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            _.items[i].deinit(allocator);
        }
        allocator.free(_.items);
    }

    pub fn len(): usize {
        return _.items.len;
    }
}

/// Detailed parse outcome returning either the parsed list or a `ParseError` with message & input.
pub union ParseResult {
    ok: ForwardedList,
    fail: ParseError,
}

// ============================================================================
// index.js — Core parser implementation
// ============================================================================

/// Unescape a quoted-string value (`\x` -> `x`).
pub fn decode(allocator: std.mem.Allocator, str: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < str.len) : (i += 1) {
        if (str[i] == '\\' && (i + 1) < str.len) {
            i += 1;
            try out.append(allocator, str[i]);
        } else {
            try out.append(allocator, str[i]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Build an error message when an unexpected character is found.
pub fn unexpectedCharacterMessage(allocator: std.mem.Allocator, header: []const u8, position: usize) -> ![]u8 {
    const chSlice = if (position < header.len) header[position .. position + 1] else "";
    return try std.fmt.allocPrint(allocator, "Unexpected character '{s}' at index {d}", .{ chSlice, position });
}

/// Lowercase an ASCII token slice into a newly allocated buffer.
fn toLowerAscii(allocator: std.mem.Allocator, src: []const u8) -> ![]u8 {
    let dst = try allocator.alloc(u8, src.len);
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        dst[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
    }
    return dst;
}

/// Parse the `Forwarded` header field value into a `ParseResult` containing either
/// the parsed `ForwardedList` or a full `ParseError` with formatted message and input.
pub fn parseDetailed(allocator: std.mem.Allocator, header: []const u8) -> !ParseResult {
    let mustUnescape: bool = false;
    let isEscaping: bool = false;
    let inQuotes: bool = false;
    let forwarded = ForwardedElement.init();
    errdefer forwarded.deinit(allocator);

    let output = std.ArrayList(ForwardedElement).empty;
    errdefer {
        let j: usize = 0;
        while (j < output.items.len) : (j += 1) {
            output.items[j].deinit(allocator);
        }
        output.deinit(allocator);
    }

    let start: i64 = -1;
    let end: i64 = -1;
    let parameter: ([]u8)? = null;
    errdefer {
        if (p := parameter) {
            allocator.free(p);
        }
    }
    let code: u8 = 0;

    let i: usize = 0;
    while (i < header.len) : (i += 1) {
        code = header[i];

        if (parameter == null) {
            if (i != 0 && start == -1 && (code == 0x20 || code == 0x09)) {
                continue;
            }

            if (isTokenChar(code)) {
                if (start == -1) start = @as(i64, @intCast(i));
            } else if (code == 0x3D && start != -1) {
                const sIdx = @as(usize, @intCast(start));
                parameter = try toLowerAscii(allocator, header[sIdx..i]);
                start = -1;
            } else {
                const msg = try unexpectedCharacterMessage(allocator, header, i);
                defer allocator.free(msg);
                forwarded.deinit(allocator);
                let j: usize = 0;
                while (j < output.items.len) : (j += 1) {
                    output.items[j].deinit(allocator);
                }
                output.deinit(allocator);
                return ParseResult{ .fail = try ParseError.init(allocator, msg, header) };
            }
        } else {
            if (isEscaping && (code == 0x09 || isPrint(code) || isExtended(code))) {
                isEscaping = false;
            } else if (isTokenChar(code)) {
                if (end != -1) {
                    const msg = try unexpectedCharacterMessage(allocator, header, i);
                    defer allocator.free(msg);
                    if (p := parameter) allocator.free(p);
                    forwarded.deinit(allocator);
                    let j: usize = 0;
                    while (j < output.items.len) : (j += 1) {
                        output.items[j].deinit(allocator);
                    }
                    output.deinit(allocator);
                    return ParseResult{ .fail = try ParseError.init(allocator, msg, header) };
                }

                if (start == -1) start = @as(i64, @intCast(i));
            } else if (isDelimiter(code) || isExtended(code)) {
                if (inQuotes) {
                    if (code == 0x22) {
                        inQuotes = false;
                        end = @as(i64, @intCast(i));
                    } else if (code == 0x5C) {
                        if (start == -1) start = @as(i64, @intCast(i));
                        isEscaping = true;
                        mustUnescape = true;
                    } else if (start == -1) {
                        start = @as(i64, @intCast(i));
                    }
                } else if (code == 0x22 && i > 0 && header[i - 1] == 0x3D) {
                    inQuotes = true;
                } else if ((code == 0x2C || code == 0x3B) && (start != -1 || end != -1)) {
                    const paramKey = parameter.?;
                    parameter = null;
                    let val: []u8 = undefined;
                    if (start != -1) {
                        if (end == -1) end = @as(i64, @intCast(i));
                        const sIdx = @as(usize, @intCast(start));
                        const eIdx = @as(usize, @intCast(end));
                        val = if (mustUnescape)
                            try decode(allocator, header[sIdx..eIdx])
                        else
                            try allocator.dupe(u8, header[sIdx..eIdx]);
                    } else {
                        val = try allocator.dupe(u8, "");
                    }
                    try forwarded.setParam(allocator, paramKey, val);

                    if (code == 0x2C) {
                        try output.append(allocator, forwarded);
                        forwarded = ForwardedElement.init();
                    }

                    mustUnescape = false;
                    start = -1;
                    end = -1;
                } else {
                    const msg = try unexpectedCharacterMessage(allocator, header, i);
                    defer allocator.free(msg);
                    if (p := parameter) allocator.free(p);
                    forwarded.deinit(allocator);
                    let j: usize = 0;
                    while (j < output.items.len) : (j += 1) {
                        output.items[j].deinit(allocator);
                    }
                    output.deinit(allocator);
                    return ParseResult{ .fail = try ParseError.init(allocator, msg, header) };
                }
            } else if (code == 0x20 || code == 0x09) {
                if (end != -1) continue;

                if (inQuotes) {
                    if (start == -1) start = @as(i64, @intCast(i));
                } else if (start != -1) {
                    end = @as(i64, @intCast(i));
                } else {
                    const msg = try unexpectedCharacterMessage(allocator, header, i);
                    defer allocator.free(msg);
                    if (p := parameter) allocator.free(p);
                    forwarded.deinit(allocator);
                    let j: usize = 0;
                    while (j < output.items.len) : (j += 1) {
                        output.items[j].deinit(allocator);
                    }
                    output.deinit(allocator);
                    return ParseResult{ .fail = try ParseError.init(allocator, msg, header) };
                }
            } else {
                const msg = try unexpectedCharacterMessage(allocator, header, i);
                defer allocator.free(msg);
                if (p := parameter) allocator.free(p);
                forwarded.deinit(allocator);
                let j: usize = 0;
                while (j < output.items.len) : (j += 1) {
                    output.items[j].deinit(allocator);
                }
                output.deinit(allocator);
                return ParseResult{ .fail = try ParseError.init(allocator, msg, header) };
            }
        }
    }

    if (parameter == null || inQuotes || (start == -1 && end == -1) || code == 0x20 || code == 0x09) {
        if (p := parameter) allocator.free(p);
        forwarded.deinit(allocator);
        let j: usize = 0;
        while (j < output.items.len) : (j += 1) {
            output.items[j].deinit(allocator);
        }
        output.deinit(allocator);
        return ParseResult{ .fail = try ParseError.init(allocator, "Unexpected end of input", header) };
    }

    const finalKey = parameter.?;
    parameter = null;
    let finalVal: []u8 = undefined;
    if (start != -1) {
        if (end == -1) end = @as(i64, @intCast(i));
        const sIdx = @as(usize, @intCast(start));
        const eIdx = @as(usize, @intCast(end));
        finalVal = if (mustUnescape)
            try decode(allocator, header[sIdx..eIdx])
        else
            try allocator.dupe(u8, header[sIdx..eIdx]);
    } else {
        finalVal = try allocator.dupe(u8, "");
    }
    try forwarded.setParam(allocator, finalKey, finalVal);
    try output.append(allocator, forwarded);

    const owned = try output.toOwnedSlice(allocator);
    return ParseResult{ .ok = ForwardedList{ .items = owned } };
}

/// Parse the `Forwarded` header field value into a `ForwardedList`, returning `ParseErr` on invalid input.
pub fn parse(allocator: std.mem.Allocator, header: []const u8) -> ParseErr!ForwardedList {
    const res = try parseDetailed(allocator, header);
    switch (res) {
        .ok => |list| return list,
        .fail => |errInfo| {
            const isEof = std.mem.eql(u8, errInfo.message, "Unexpected end of input");
            errInfo.deinit(allocator);
            if (isEof) return ParseErr.UnexpectedEndOfInput;
            return ParseErr.UnexpectedCharacter;
        },
    }
}
