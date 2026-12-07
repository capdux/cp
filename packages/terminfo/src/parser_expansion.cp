// Parametrized capability string expansion parser
// 1:1 port of terminfo/src/parser/expansion.rs

const std = @import("std");
import { parseNumber } from "./parser_util.cp";

/// Constant operand inside an expansion expression.
pub union(enum) Constant {
    Character: u8,
    Integer: i32,
}

/// Variable access opcode inside an expansion expression.
pub union(enum) Variable {
    /// `%l` — push string length.
    Length,
    /// `%p1`..`%p9` — push parameter 0..8.
    Push: u8,
    /// `%Pa`..`%Pz` (dynamic=true) or `%PA`..`%PZ` (dynamic=false).
    Set: struct { dynamic: bool, index: u8 },
    /// `%ga`..`%gz` (dynamic=true) or `%gA`..`%gZ` (dynamic=false).
    Get: struct { dynamic: bool, index: u8 },
}

/// Unary operator opcode.
pub enum Unary {
    /// `%!` logical NOT.
    Not,
    /// `%~` bitwise NOT.
    BitNot,
}

/// Binary operator opcode.
pub enum Binary {
    Add,
    Subtract,
    Multiply,
    Divide,
    Remainder,
    BitAnd,
    BitOr,
    BitXor,
    And,
    Or,
    Equal,
    Greater,
    Lesser,
}

/// Stack operation opcode.
pub union(enum) Operation {
    /// `%i` — increment first two parameters by 1.
    Increment,
    UnaryOp: Unary,
    BinaryOp: Binary,
}

/// Conditional control flow opcode (`%?`, `%t`, `%e`, `%;`).
pub enum Conditional {
    If,
    Then,
    Else,
    End,
}

/// Output format specifier for `%[flags][width][.precision]<fmt>`.
pub enum Format {
    Chr,
    Uni,
    Str,
    Decimal,
    Oct,
    Hex,
    HexUpper,
}

/// Print formatting flags.
pub struct Flags {
    pub width: usize = 0,
    pub precision: usize = 0,
    pub alternate: bool = false,
    pub left: bool = false,
    pub sign: bool = false,
    pub space: bool = false,
}

/// Print directive with flags and format specifier.
pub struct Print {
    pub flags: Flags,
    pub format: Format,
}

/// Single parsed token from a terminfo expansion string.
pub union(enum) ExpansionItem {
    String: []const u8,
    ConstantItem: Constant,
    VariableItem: Variable,
    OperationItem: Operation,
    ConditionalItem: Conditional,
    PrintItem: Print,
}

/// Result of parsing one token from an expansion byte slice.
pub struct ExpansionParseResult {
    pub rest: []const u8,
    pub item: ExpansionItem,
}

/// Parses the next expansion token from `input`, or returns `null` if invalid/empty.
pub fn parseExpansion(input: []const u8) -> ExpansionParseResult? {
    if (input.len == 0) {
        return null;
    }
    if (input[0] != '%') {
        let i: usize = 0;
        while (i < input.len and input[i] != '%') : (i += 1) {}
        return ExpansionParseResult {
            rest: input[i..],
            item: ExpansionItem { .String = input[0..i] },
        };
    }

    if (input.len < 2) {
        return null;
    }
    const after_pct = input[1..];
    const tag_ch = after_pct[0];

    // `%%` literal percent
    if (tag_ch == '%') {
        return ExpansionParseResult {
            rest: after_pct[1..],
            item: ExpansionItem { .String = "%" },
        };
    }

    // Character constant `'c'`
    if (tag_ch == '\'') {
        if (after_pct.len < 3 or after_pct[2] != '\'') {
            return null;
        }
        return ExpansionParseResult {
            rest: after_pct[3..],
            item: ExpansionItem { .ConstantItem = Constant { .Character = after_pct[1] } },
        };
    }

    // Integer constant `{nnn}`
    if (tag_ch == '{') {
        let i: usize = 1;
        while (i < after_pct.len and after_pct[i] >= '0' and after_pct[i] <= '9') : (i += 1) {}
        if (i >= after_pct.len or after_pct[i] != '}') {
            return null;
        }
        return ExpansionParseResult {
            rest: after_pct[i + 1 ..],
            item: ExpansionItem { .ConstantItem = Constant { .Integer = parseNumber(after_pct[1..i]) } },
        };
    }

    // Variables: `%l`, `%p1..9`, `%Pa..z`, `%PA..Z`, `%ga..z`, `%gA..Z`
    if (tag_ch == 'l') {
        return ExpansionParseResult {
            rest: after_pct[1..],
            item: ExpansionItem { .VariableItem = Variable { .Length = {} } },
        };
    }
    if (tag_ch == 'p') {
        if (after_pct.len < 2 or after_pct[1] < '1' or after_pct[1] > '9') {
            return null;
        }
        return ExpansionParseResult {
            rest: after_pct[2..],
            item: ExpansionItem { .VariableItem = Variable { .Push = after_pct[1] - '1' } },
        };
    }
    if (tag_ch == 'P') {
        if (after_pct.len < 2) {
            return null;
        }
        const v = after_pct[1];
        if (v >= 'a' and v <= 'z') {
            return ExpansionParseResult {
                rest: after_pct[2..],
                item: ExpansionItem { .VariableItem = Variable { .Set = .{ .dynamic = true, .index = v - 'a' } } },
            };
        }
        if (v >= 'A' and v <= 'Z') {
            return ExpansionParseResult {
                rest: after_pct[2..],
                item: ExpansionItem { .VariableItem = Variable { .Set = .{ .dynamic = false, .index = v - 'A' } } },
            };
        }
        return null;
    }
    if (tag_ch == 'g') {
        if (after_pct.len < 2) {
            return null;
        }
        const v = after_pct[1];
        if (v >= 'a' and v <= 'z') {
            return ExpansionParseResult {
                rest: after_pct[2..],
                item: ExpansionItem { .VariableItem = Variable { .Get = .{ .dynamic = true, .index = v - 'a' } } },
            };
        }
        if (v >= 'A' and v <= 'Z') {
            return ExpansionParseResult {
                rest: after_pct[2..],
                item: ExpansionItem { .VariableItem = Variable { .Get = .{ .dynamic = false, .index = v - 'A' } } },
            };
        }
        return null;
    }

    // Operations
    if (op := parseOp(tag_ch)) {
        return ExpansionParseResult {
            rest: after_pct[1..],
            item: ExpansionItem { .OperationItem = op },
        };
    }

    // Conditionals
    if (tag_ch == '?') {
        return ExpansionParseResult { rest: after_pct[1..], item: ExpansionItem { .ConditionalItem = Conditional.If } };
    }
    if (tag_ch == 't') {
        return ExpansionParseResult { rest: after_pct[1..], item: ExpansionItem { .ConditionalItem = Conditional.Then } };
    }
    if (tag_ch == 'e') {
        return ExpansionParseResult { rest: after_pct[1..], item: ExpansionItem { .ConditionalItem = Conditional.Else } };
    }
    if (tag_ch == ';') {
        return ExpansionParseResult { rest: after_pct[1..], item: ExpansionItem { .ConditionalItem = Conditional.End } };
    }

    // Print specifier: `[:][flags][width][.precision]<d|o|x|X|s|c|u>`
    return parsePrint(after_pct);
}

fn parseOp(ch: u8) -> Operation? {
    return switch (ch) {
        '+' => Operation { .BinaryOp = Binary.Add },
        '-' => Operation { .BinaryOp = Binary.Subtract },
        '*' => Operation { .BinaryOp = Binary.Multiply },
        '/' => Operation { .BinaryOp = Binary.Divide },
        'm' => Operation { .BinaryOp = Binary.Remainder },
        'i' => Operation { .Increment = {} },
        '&' => Operation { .BinaryOp = Binary.BitAnd },
        '|' => Operation { .BinaryOp = Binary.BitOr },
        '^' => Operation { .BinaryOp = Binary.BitXor },
        '~' => Operation { .UnaryOp = Unary.BitNot },
        'A' => Operation { .BinaryOp = Binary.And },
        'O' => Operation { .BinaryOp = Binary.Or },
        '!' => Operation { .UnaryOp = Unary.Not },
        '=' => Operation { .BinaryOp = Binary.Equal },
        '>' => Operation { .BinaryOp = Binary.Greater },
        '<' => Operation { .BinaryOp = Binary.Lesser },
        else => null,
    };
}

fn isFlagChar(ch: u8) -> bool {
    return ch == ' ' or ch == '-' or ch == '+' or ch == '#';
}

fn parsePrint(slice: []const u8) -> ExpansionParseResult? {
    let pos: usize = 0;
    if (pos < slice.len and slice[pos] == ':') {
        pos += 1;
    }
    let flags = Flags {};
    while (pos < slice.len and isFlagChar(slice[pos])) : (pos += 1) {
        switch (slice[pos]) {
            '#' => flags.alternate = true,
            '-' => flags.left = true,
            '+' => flags.sign = true,
            ' ' => flags.space = true,
            else => {},
        }
    }
    const width_start = pos;
    while (pos < slice.len and slice[pos] >= '0' and slice[pos] <= '9') : (pos += 1) {}
    if (pos > width_start) {
        flags.width = @as(usize, @intCast(parseNumber(slice[width_start..pos])));
    }
    if (pos < slice.len and slice[pos] == '.') {
        pos += 1;
        const prec_start = pos;
        while (pos < slice.len and slice[pos] >= '0' and slice[pos] <= '9') : (pos += 1) {}
        if (pos > prec_start) {
            flags.precision = @as(usize, @intCast(parseNumber(slice[prec_start..pos])));
        }
    }
    if (pos >= slice.len) {
        return null;
    }
    const fmt: Format = switch (slice[pos]) {
        'd' => Format.Decimal,
        'o' => Format.Oct,
        'x' => Format.Hex,
        'X' => Format.HexUpper,
        's' => Format.Str,
        'c' => Format.Chr,
        'u' => Format.Uni,
        else => return null,
    };
    return ExpansionParseResult {
        rest: slice[pos + 1 ..],
        item: ExpansionItem { .PrintItem = Print { flags: flags, format: fmt } },
    };
}
