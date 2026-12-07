// Parser utility helpers (1:1 port of terminfo/src/parser/util.rs)

const std = @import("std");

const NONE: u8 = 0x00;
const PRINT: u8 = 0x01;
const SPACE: u8 = 0x02;
const CONTROL: u8 = 0x04;
const PIPE: u8 = 0x08;
const COMMA: u8 = 0x10;
const EOL: u8 = 0x20;

fn asciiFlags(ch: u8) -> u8 {
    if (ch == '\t') {
        return SPACE;
    }
    if (ch == '\n' or ch == '\r') {
        return EOL;
    }
    if (ch == ' ') {
        return PRINT | SPACE;
    }
    if (ch == '#') {
        return PRINT | CONTROL;
    }
    if (ch == ',') {
        return PRINT | COMMA | CONTROL;
    }
    if (ch == '=') {
        return PRINT | CONTROL;
    }
    if (ch == '|') {
        return PRINT | PIPE;
    }
    if (ch >= 0x21 and ch <= 0x7E) {
        return PRINT;
    }
    return NONE;
}

/// Returns `true` if `ch` is horizontal whitespace (`' '` or `'\t'`).
pub fn isWs(ch: u8) -> bool {
    return (asciiFlags(ch) & SPACE) == SPACE;
}

/// Returns `true` if `ch` is an end-of-line character (`'\n'` or `'\r'`).
pub fn isEol(ch: u8) -> bool {
    return (asciiFlags(ch) & EOL) == EOL;
}

/// Returns `true` if `ch` is printable ASCII other than `'|'`.
pub fn isPrintableNoPipe(ch: u8) -> bool {
    return (asciiFlags(ch) & (PRINT | PIPE)) == PRINT;
}

/// Returns `true` if `ch` is printable ASCII other than `','`.
pub fn isPrintableNoComma(ch: u8) -> bool {
    return (asciiFlags(ch) & (PRINT | COMMA)) == PRINT;
}

/// Returns `true` if `ch` is printable ASCII other than control delimiters (`'#'`, `','`, `'='`).
pub fn isPrintableNoControl(ch: u8) -> bool {
    return (asciiFlags(ch) & (PRINT | CONTROL)) == PRINT;
}

/// Parses an unsigned decimal digit sequence into `i32` using saturating arithmetic.
pub fn parseNumber(bytes: []const u8) -> i32 {
    let n: i32 = 0;
    for (ch of bytes) {
        if (ch >= '0' and ch <= '9') {
            const d: i32 = @as(i32, @intCast(ch - '0'));
            const mul_res = @mulWithOverflow(n, 10);
            if (mul_res[1] != 0) {
                n = std.math.maxInt(i32);
            } else {
                const add_res = @addWithOverflow(mul_res[0], d);
                n = if (add_res[1] != 0) std.math.maxInt(i32) else add_res[0];
            }
        }
    }
    return n;
}

/// Unescapes terminfo source string escapes (`\E`, `\n`, `\r`, `\t`, `\0`, `\nnn`, `^X`, etc.).
pub fn unescape(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        i += 1;
        if (ch == '\\') {
            if (i >= input.len) {
                break;
            }
            const next_ch = input[i];
            i += 1;
            switch (next_ch) {
                'a' => try out.append(allocator, 0x07),
                'b' => try out.append(allocator, 0x08),
                'E', 'e' => try out.append(allocator, 0x1B),
                'f' => try out.append(allocator, 0x0C),
                'l', 'n' => try out.append(allocator, '\n'),
                'r' => try out.append(allocator, '\r'),
                's' => try out.append(allocator, ' '),
                't' => try out.append(allocator, '\t'),
                '^' => try out.append(allocator, '^'),
                '\\' => try out.append(allocator, '\\'),
                ',' => try out.append(allocator, ','),
                ':' => try out.append(allocator, ':'),
                '0' => {
                    if (i + 1 < input.len and isDigit(input[i]) and isDigit(input[i + 1])) {
                        const b = input[i];
                        const c = input[i + 1];
                        i += 2;
                        const oct_buf: [3]u8 = ['0', b, c];
                        if (val := std.fmt.parseInt(u8, &oct_buf, 8) catch null) {
                            try out.append(allocator, val);
                        } else {
                            try out.appendSlice(allocator, &oct_buf);
                        }
                    } else {
                        try out.append(allocator, 0x00);
                    }
                },
                '1'...'9' => {
                    if (i + 1 < input.len and isDigit(input[i]) and isDigit(input[i + 1])) {
                        const b = input[i];
                        const c = input[i + 1];
                        i += 2;
                        const oct_buf: [3]u8 = [next_ch, b, c];
                        if (val := std.fmt.parseInt(u8, &oct_buf, 8) catch null) {
                            try out.append(allocator, val);
                        } else {
                            try out.appendSlice(allocator, &oct_buf);
                        }
                    } else if (i < input.len) {
                        const b = input[i];
                        i += 1;
                        try out.append(allocator, '\\');
                        try out.append(allocator, next_ch);
                        try out.append(allocator, b);
                    } else {
                        try out.append(allocator, '\\');
                        try out.append(allocator, next_ch);
                    }
                },
                else => {
                    try out.append(allocator, '\\');
                    try out.append(allocator, next_ch);
                },
            }
        } else if (ch == '^') {
            if (i >= input.len) {
                break;
            }
            const next_ch = input[i];
            i += 1;
            if (next_ch >= 'A' and next_ch <= 'Z') {
                try out.append(allocator, next_ch - 'A' + 1);
            } else if (next_ch >= 'a' and next_ch <= 'z') {
                try out.append(allocator, next_ch - 'a' + 1);
            } else {
                try out.append(allocator, '^');
                try out.append(allocator, next_ch);
            }
        } else {
            try out.append(allocator, ch);
        }
    }

    return out.toOwnedSlice(allocator);
}

fn isDigit(ch: u8) -> bool {
    return ch >= '0' and ch <= '9';
}
