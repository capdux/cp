// WHATWG URLPattern Tokenizer (https://urlpattern.spec.whatwg.org/#tokenizing).
// Mirrors crates.io/urlpattern@0.6.0 src/tokenizer.rs.

const std = @import("std");
import { UrlPatternErr } from "./error.cp";

pub enum TokenType: u8 {
    Open = 0,
    Close = 1,
    Regexp = 2,
    Name = 3,
    Char = 4,
    EscapedChar = 5,
    OtherModifier = 6,
    Asterisk = 7,
    End = 8,
    InvalidChar = 9,
}

pub struct Token {
    kind: TokenType;
    index: usize;
    value: []const u8;

    pub static fn init(kind: TokenType, index: usize, value: []const u8): Token {
        return .{ .kind = kind, .index = index, .value = value };
    }
}

pub enum TokenizePolicy: u8 {
    Strict = 0,
    Lenient = 1,
}

/// Checks whether a Unicode scalar value is a valid WHATWG URLPattern identifier start.
pub fn isIdentifierStart(cp: u21): bool {
    if (cp == '$' or cp == '_') return true;
    if ((cp >= 'a' and cp <= 'z') or (cp >= 'A' and cp <= 'Z')) return true;
    // Non-ASCII letters (Latin-1 Supplement, Latin Extended, Greek, Cyrillic, CJK, etc.)
    if (cp >= 0xC0 and cp <= 0xD6) return true;
    if (cp >= 0xD8 and cp <= 0xF6) return true;
    if (cp >= 0xF8 and cp <= 0x02FF) return true;
    if (cp >= 0x0370 and cp <= 0x1FFF) return true;
    if (cp >= 0x3040 and cp <= 0x9FFF) return true;
    return false;
}

/// Checks whether a Unicode scalar value is a valid WHATWG URLPattern identifier continuation.
pub fn isIdentifierPart(cp: u21): bool {
    if (isIdentifierStart(cp)) return true;
    if (cp >= '0' and cp <= '9') return true;
    if (cp == 0x200C or cp == 0x200D) return true;
    return false;
}

fn decodeCodepointAt(input: []const u8, pos: usize): struct { cp: u21, len: usize } {
    if (pos >= input.len) return .{ .cp = 0, .len = 0 };
    const seq_len = std.unicode.utf8ByteSequenceLength(input[pos]) catch return .{ .cp = input[pos], .len = 1 };
    if (pos + seq_len > input.len) return .{ .cp = input[pos], .len = 1 };
    const cp = std.unicode.utf8Decode(input[pos..(pos + seq_len)]) catch return .{ .cp = input[pos], .len = 1 };
    return .{ .cp = cp, .len = seq_len };
}

struct TokenizerState {
    input: []const u8;
    policy: TokenizePolicy;
    tokens: std.ArrayList(Token) = .empty;
    index: usize = 0;
    next_index: usize = 0;
    code_point: u21 = 0;
    has_cp: bool = false;

    fn getNextCodepoint(*_) {
        if (_.next_index >= _.input.len) {
            _.has_cp = false;
            _.code_point = 0;
            return;
        }
        const decoded = decodeCodepointAt(_.input, _.next_index);
        _.code_point = decoded.cp;
        _.next_index += decoded.len;
        _.has_cp = true;
    }

    fn seekAndGetNext(*_, pos: usize) {
        _.next_index = pos;
        _.getNextCodepoint();
    }

    fn addToken(*_, allocator: std.mem.Allocator, kind: TokenType, next_pos: usize, value_pos: usize, value_len: usize): void! {
        const val = _.input[value_pos..(value_pos + value_len)];
        try _.tokens.append(allocator, Token.init(kind, _.index, val));
        _.index = next_pos;
    }

    fn addTokenDefaultLen(*_, allocator: std.mem.Allocator, kind: TokenType, next_pos: usize, value_pos: usize): void! {
        try _.addToken(allocator, kind, next_pos, value_pos, next_pos - value_pos);
    }

    fn addTokenDefault(*_, allocator: std.mem.Allocator, kind: TokenType): void! {
        try _.addTokenDefaultLen(allocator, kind, _.next_index, _.index);
    }

    fn processError(*_, allocator: std.mem.Allocator, next_pos: usize, value_pos: usize, err_code: UrlPatternErr): void! {
        if (_.policy == TokenizePolicy.Strict) {
            return err_code;
        }
        try _.addTokenDefaultLen(allocator, TokenType.InvalidChar, next_pos, value_pos);
    }

    fn run(*_, allocator: std.mem.Allocator): void! {
        while (_.index < _.input.len) {
            _.seekAndGetNext(_.index);
            if (!_.has_cp) break;
            const c = _.code_point;

            if (c == '*') {
                try _.addTokenDefault(allocator, TokenType.Asterisk);
                continue;
            }
            if (c == '+' or c == '?') {
                try _.addTokenDefault(allocator, TokenType.OtherModifier);
                continue;
            }
            if (c == '\\') {
                if (_.index == _.input.len - 1) {
                    try _.processError(allocator, _.next_index, _.index, UrlPatternErr.IncompleteEscapeCode);
                    continue;
                }
                const escaped_index = _.next_index;
                _.getNextCodepoint();
                try _.addTokenDefaultLen(allocator, TokenType.EscapedChar, _.next_index, escaped_index);
                continue;
            }
            if (c == '{') {
                try _.addTokenDefault(allocator, TokenType.Open);
                continue;
            }
            if (c == '}') {
                try _.addTokenDefault(allocator, TokenType.Close);
                continue;
            }
            if (c == ':') {
                let name_pos = _.next_index;
                let name_start = name_pos;
                while (name_pos < _.input.len) {
                    _.seekAndGetNext(name_pos);
                    const first = (name_pos == name_start);
                    const valid = if (first) isIdentifierStart(_.code_point) else isIdentifierPart(_.code_point);
                    if (!valid) break;
                    name_pos = _.next_index;
                }
                if (name_pos <= name_start) {
                    try _.processError(allocator, name_start, _.index, UrlPatternErr.InvalidName);
                    continue;
                }
                try _.addTokenDefaultLen(allocator, TokenType.Name, name_pos, name_start);
                continue;
            }
            if (c == '(') {
                let depth: usize = 1;
                let regexp_pos = _.next_index;
                const regexp_start = regexp_pos;
                let had_error = false;
                while (regexp_pos < _.input.len) {
                    _.seekAndGetNext(regexp_pos);
                    if (_.code_point > 0x7F) {
                        try _.processError(allocator, regexp_start, _.index, UrlPatternErr.InvalidRegex);
                        had_error = true;
                        break;
                    }
                    if (regexp_pos == regexp_start and _.code_point == '?') {
                        try _.processError(allocator, regexp_start, _.index, UrlPatternErr.InvalidRegex);
                        had_error = true;
                        break;
                    }
                    if (_.code_point == '\\') {
                        if (regexp_pos == _.input.len - 1) {
                            try _.processError(allocator, regexp_start, _.index, UrlPatternErr.InvalidRegex);
                            had_error = true;
                            break;
                        }
                        _.getNextCodepoint();
                        if (_.code_point > 0x7F) {
                            try _.processError(allocator, regexp_start, _.index, UrlPatternErr.InvalidRegex);
                            had_error = true;
                            break;
                        }
                        regexp_pos = _.next_index;
                        continue;
                    }
                    if (_.code_point == ')') {
                        depth -= 1;
                        if (depth == 0) {
                            regexp_pos = _.next_index;
                            break;
                        }
                    } else if (_.code_point == '(') {
                        depth += 1;
                        if (regexp_pos == _.input.len - 1) {
                            try _.processError(allocator, regexp_start, _.index, UrlPatternErr.InvalidRegex);
                            had_error = true;
                            break;
                        }
                        const temp_pos = _.next_index;
                        _.getNextCodepoint();
                        if (_.code_point != '?') {
                            try _.processError(allocator, regexp_start, _.index, UrlPatternErr.InvalidRegex);
                            had_error = true;
                            break;
                        }
                        _.next_index = temp_pos;
                    }
                    regexp_pos = _.next_index;
                }
                if (had_error) continue;
                if (depth != 0) {
                    try _.processError(allocator, regexp_start, _.index, UrlPatternErr.InvalidRegex);
                    continue;
                }
                const regexp_len = regexp_pos - regexp_start - 1;
                if (regexp_len == 0) {
                    try _.processError(allocator, regexp_start, _.index, UrlPatternErr.InvalidRegex);
                    continue;
                }
                try _.addToken(allocator, TokenType.Regexp, regexp_pos, regexp_start, regexp_len);
                continue;
            }

            try _.addTokenDefault(allocator, TokenType.Char);
        }
        try _.addToken(allocator, TokenType.End, _.index, _.index, 0);
    }
}

/// Tokenizes a URLPattern component pattern string according to the WHATWG spec.
pub fn tokenize(allocator: std.mem.Allocator, input: []const u8, policy: TokenizePolicy): ([]Token)! {
    let st = TokenizerState {
        .input = input,
        .policy = policy,
    };
    errdefer st.tokens.deinit(allocator);
    try st.run(allocator);
    return st.tokens.toOwnedSlice(allocator);
}
