// HTML Server-Sent Events (SSE) ABNF streaming line parser.
const std = @import("std");

/// Field name and optional value parsed from an SSE line.
pub struct FieldPair {
    pub name: []const u8;
    pub value: ([]const u8)?;
}

/// A parsed raw SSE line before event assembly.
pub union(enum) RawEventLine {
    comment: []const u8,
    field: FieldPair,
    empty: void,
}

/// Successful line parse result with remaining unconsumed slice.
pub struct ParsedLine {
    pub rest: []const u8;
    pub line: RawEventLine;
}

/// Streaming line parse outcome: either a complete line or needing more bytes.
pub union(enum) LineParseResult {
    ok: ParsedLine,
    incomplete: void,
}

pub fn isLf(c: u21): bool {
    return c == 0x000A;
}

pub fn isCr(c: u21): bool {
    return c == 0x000D;
}

pub fn isSpace(c: u21): bool {
    return c == 0x0020;
}

pub fn isColon(c: u21): bool {
    return c == 0x003A;
}

pub fn isBom(c: u21): bool {
    return c == 0xFEFF;
}

pub fn isNameChar(c: u21): bool {
    return c != 0x000A and c != 0x000D and c != 0x003A and c <= 0x10FFFF;
}

pub fn isAnyChar(c: u21): bool {
    return c != 0x000A and c != 0x000D and c <= 0x10FFFF;
}

/// Match an end-of-line sequence (`\r\n`, `\r`, or `\n`) at `pos`.
/// Returns the index immediately after the EOL, or `null` if incomplete.
fn matchEndOfLine(input: []const u8, pos: usize): usize? {
    if (pos >= input.len) {
        return null;
    }
    if (input[pos] == '\n') {
        return pos + 1;
    }
    if (input[pos] == '\r') {
        if (pos + 1 < input.len) {
            if (input[pos + 1] == '\n') {
                return pos + 2;
            }
            return pos + 1;
        }
        // Trailing '\r' at buffer end might be the first byte of '\r\n'.
        return null;
    }
    return null;
}

/// Scan forward until CR or LF; returns index of CR/LF or `null` if none found.
fn findEolStart(input: []const u8, start: usize): usize? {
    let i = start;
    while (i < input.len) {
        if (input[i] == '\n' or input[i] == '\r') {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Parse one streaming SSE line according to the HTML EventSource ABNF:
///   comment = ":" *any-char end-of-line
///   field   = 1*name-char [ ":" [ " " ] *any-char ] end-of-line
///   empty   = end-of-line
pub fn parseLine(input: []const u8): LineParseResult {
    if (input.len == 0) {
        return .{ .incomplete = {} };
    }

    // Empty line
    if (input[0] == '\n' or input[0] == '\r') {
        const after_eol = matchEndOfLine(input, 0) orelse {
            return .{ .incomplete = {} };
        };
        return .{
            .ok = .{
                .rest = input[after_eol..],
                .line = .{ .empty = {} },
            },
        };
    }

    // Comment line: ':' *any-char end-of-line
    if (input[0] == ':') {
        const eol_pos = findEolStart(input, 1) orelse {
            return .{ .incomplete = {} };
        };
        const after_eol = matchEndOfLine(input, eol_pos) orelse {
            return .{ .incomplete = {} };
        };
        return .{
            .ok = .{
                .rest = input[after_eol..],
                .line = .{ .comment = input[1..eol_pos] },
            },
        };
    }

    // Field line: 1*name-char [ ':' [ ' ' ] *any-char ] end-of-line
    let i: usize = 0;
    while (i < input.len and input[i] != ':' and input[i] != '\n' and input[i] != '\r') {
        i += 1;
    }
    if (i >= input.len) {
        return .{ .incomplete = {} };
    }

    const name = input[0..i];
    if (input[i] == ':') {
        let val_start = i + 1;
        if (val_start < input.len and input[val_start] == ' ') {
            val_start += 1;
        }
        const eol_pos = findEolStart(input, val_start) orelse {
            return .{ .incomplete = {} };
        };
        const after_eol = matchEndOfLine(input, eol_pos) orelse {
            return .{ .incomplete = {} };
        };
        return .{
            .ok = .{
                .rest = input[after_eol..],
                .line = .{ .field = .{ .name = name, .value = input[val_start..eol_pos] } },
            },
        };
    }

    // Field with no colon
    const after_eol = matchEndOfLine(input, i) orelse {
        return .{ .incomplete = {} };
    };
    return .{
        .ok = .{
            .rest = input[after_eol..],
            .line = .{ .field = .{ .name = name, .value = null } },
        },
    };
}
