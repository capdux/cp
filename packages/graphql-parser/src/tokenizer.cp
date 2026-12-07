// GraphQL tokenizer matching upstream `graphql_parser::tokenizer`.

const std = @import("std");
import { Pos } from "./position.cp";

/// Lexical token kind in GraphQL source.
pub enum Kind {
    Punctuator,
    Name,
    IntValue,
    FloatValue,
    StringValue,
    BlockString,
}

/// A single lexical token borrowing its text slice from the input source.
pub struct Token {
    kind: Kind;
    value: []const u8;
    pos: Pos;

    pub static fn init(kind: Kind, value: []const u8, pos: Pos): Token {
        return .{ .kind = kind, .value = value, .pos = pos };
    }

    pub fn isPunct(s: []const u8): bool {
        return _.kind == .Punctuator and std.mem.eql(u8, _.value, s);
    }

    pub fn isName(s: []const u8): bool {
        return _.kind == .Name and std.mem.eql(u8, _.value, s);
    }

    pub fn eql(other: Token): bool {
        return _.kind == other.kind and std.mem.eql(u8, _.value, other.value);
    }
}

/// Saved tokenizer state for lookahead and backtracking.
pub struct Checkpoint {
    position: Pos;
    off: usize;
}

/// Tokenizer error set.
pub enum TokenError {
    UnexpectedEof,
    UnexpectedToken,
    UnterminatedString,
    InvalidNumber,
    InvalidEscape,
    RecursionLimitExceeded,
}

/// Stateful GraphQL token stream with lookahead, checkpointing, and recursion limit tracking.
pub struct TokenStream {
    buf: []const u8;
    position: Pos;
    off: usize;
    recursion_limit: usize;
    depth: usize;
    last_error_pos: Pos;
    last_error_msg: []const u8;

    pub static fn init(src: []const u8): TokenStream {
        return initWithRecursionLimit(src, 50);
    }

    pub static fn initWithRecursionLimit(src: []const u8, recursion_limit: usize): TokenStream {
        let ts = TokenStream{
            .buf = src,
            .position = Pos.start(),
            .off = 0,
            .recursion_limit = recursion_limit,
            .depth = 0,
            .last_error_pos = Pos.start(),
            .last_error_msg = "",
        };
        ts.skipWhitespace();
        return ts;
    }

    pub fn offset(): usize {
        return _.off;
    }

    pub fn currentPos(): Pos {
        return _.position;
    }

    pub fn isEof(): bool {
        return _.off >= _.buf.len;
    }

    pub fn checkpoint(): Checkpoint {
        return .{ .position = _.position, .off = _.off };
    }

    pub fn reset(*_, cp: Checkpoint) {
        _.position = cp.position;
        _.off = cp.off;
    }

    pub fn enterRecursion(*_): TokenError!void {
        _.depth += 1;
        if (_.depth > _.recursion_limit) {
            _.last_error_pos = _.position;
            _.last_error_msg = "recursion limit exceeded";
            return TokenError.RecursionLimitExceeded;
        }
    }

    pub fn leaveRecursion(*_) {
        if (_.depth > 0) _.depth -= 1;
    }

    pub fn fail(*_, msg: []const u8, err: TokenError): TokenError {
        _.last_error_pos = _.position;
        _.last_error_msg = msg;
        return err;
    }

    /// Peeks the next token without advancing the stream.
    pub fn peek(*_): TokenError!Token? {
        if (_.off >= _.buf.len) return null;
        const cp = _.checkpoint();
        const tok = try _.nextToken();
        _.reset(cp);
        return tok;
    }

    /// Consumes and returns the next token, or `null` at EOF.
    pub fn nextOpt(*_): TokenError!Token? {
        if (_.off >= _.buf.len) return null;
        return try _.nextToken();
    }

    /// Consumes and returns the next token, or returns `UnexpectedEof`.
    pub fn nextToken(*_): TokenError!Token {
        if (_.off >= _.buf.len) {
            return _.fail("unexpected end of input", TokenError.UnexpectedEof);
        }
        const tok_pos = _.position;
        const start_off = _.off;
        const kind = try _.takeToken();
        const value = _.buf[start_off.._.off];
        _.skipWhitespace();
        return Token.init(kind, value, tok_pos);
    }

    /// Consumes a specific punctuator if present; otherwise returns `false`.
    pub fn eatPunct(*_, s: []const u8): bool {
        const cp = _.checkpoint();
        const tok = _.nextOpt() catch {
            _.reset(cp);
            return false;
        };
        if (t := tok) {
            if (t.isPunct(s)) return true;
        }
        _.reset(cp);
        return false;
    }

    /// Consumes a specific keyword/name if present; otherwise returns `false`.
    pub fn eatName(*_, s: []const u8): bool {
        const cp = _.checkpoint();
        const tok = _.nextOpt() catch {
            _.reset(cp);
            return false;
        };
        if (t := tok) {
            if (t.isName(s)) return true;
        }
        _.reset(cp);
        return false;
    }

    /// Expects and consumes a specific punctuator.
    pub fn expectPunct(*_, s: []const u8): TokenError!Token {
        const tok = try _.nextToken();
        if (!tok.isPunct(s)) {
            _.last_error_pos = tok.pos;
            _.last_error_msg = "expected punctuator";
            return TokenError.UnexpectedToken;
        }
        return tok;
    }

    /// Expects and consumes a specific keyword/name.
    pub fn expectKeyword(*_, s: []const u8): TokenError!Token {
        const tok = try _.nextToken();
        if (!tok.isName(s)) {
            _.last_error_pos = tok.pos;
            _.last_error_msg = "expected keyword";
            return TokenError.UnexpectedToken;
        }
        return tok;
    }

    /// Expects and consumes any `Name` token.
    pub fn expectName(*_): TokenError!Token {
        const tok = try _.nextToken();
        if (tok.kind != .Name) {
            _.last_error_pos = tok.pos;
            _.last_error_msg = "expected name";
            return TokenError.UnexpectedToken;
        }
        return tok;
    }

    fn takeToken(*_): TokenError!Kind {
        const b = _.buf[_.off];
        switch (b) {
            '!', '$', '(', ')', ':', '=', '@', '[', ']', '{', '|', '}' => {
                _.off += 1;
                _.position.column += 1;
                return .Punctuator;
            },
            '.' => {
                if (_.off + 3 <= _.buf.len and std.mem.eql(u8, _.buf[_.off .. _.off + 3], "...")) {
                    _.off += 3;
                    _.position.column += 3;
                    return .Punctuator;
                }
                return _.fail("unexpected '.'", TokenError.UnexpectedToken);
            },
            '_' , 'a'...'z', 'A'...'Z' => {
                while (_.off < _.buf.len and isNameContinue(_.buf[_.off])) {
                    _.off += 1;
                    _.position.column += 1;
                }
                return .Name;
            },
            '-', '0'...'9' => {
                return _.scanNumber();
            },
            '"' => {
                if (_.off + 3 <= _.buf.len and std.mem.eql(u8, _.buf[_.off .. _.off + 3], "\"\"\"")) {
                    return _.scanBlockString();
                }
                return _.scanString();
            },
            else => {
                return _.fail("unexpected character", TokenError.UnexpectedToken);
            },
        }
    }

    fn scanNumber(*_): TokenError!Kind {
        const start = _.off;
        let real_idx: usize? = null;
        let exp_idx: usize? = null;

        if (_.buf[_.off] == '-') {
            _.off += 1;
            _.position.column += 1;
        }

        while (_.off < _.buf.len) {
            const c = _.buf[_.off];
            if (c >= '0' and c <= '9') {
                _.off += 1;
                _.position.column += 1;
            } else if (c == '.' and real_idx == null and exp_idx == null) {
                real_idx = _.off - start;
                _.off += 1;
                _.position.column += 1;
            } else if ((c == 'e' or c == 'E') and exp_idx == null) {
                exp_idx = _.off - start;
                _.off += 1;
                _.position.column += 1;
                if (_.off < _.buf.len and (_.buf[_.off] == '+' or _.buf[_.off] == '-')) {
                    _.off += 1;
                    _.position.column += 1;
                }
            } else {
                break;
            }
        }

        // GraphQL forbids a number from being immediately followed by a name start or '.'
        if (_.off < _.buf.len) {
            const next_c = _.buf[_.off];
            if (next_c == '.' or isNameStart(next_c)) {
                return _.fail("invalid number suffix", TokenError.InvalidNumber);
            }
        }

        const slice = _.buf[start.._.off];
        if (real_idx != null or exp_idx != null) {
            if (!checkFloat(slice, exp_idx, real_idx)) {
                return _.fail("invalid float literal", TokenError.InvalidNumber);
            }
            return .FloatValue;
        }
        if (!checkInt(slice)) {
            return _.fail("invalid int literal", TokenError.InvalidNumber);
        }
        return .IntValue;
    }

    fn scanString(*_): TokenError!Kind {
        // Consume opening quote
        _.off += 1;
        _.position.column += 1;

        while (_.off < _.buf.len) {
            const c = _.buf[_.off];
            if (c == '"') {
                _.off += 1;
                _.position.column += 1;
                return .StringValue;
            }
            if (c == '\n' or c == '\r') {
                return _.fail("unterminated string literal", TokenError.UnterminatedString);
            }
            if (c == '\\') {
                _.off += 1;
                _.position.column += 1;
                if (_.off >= _.buf.len) {
                    return _.fail("unterminated escape sequence", TokenError.UnterminatedString);
                }
                const esc = _.buf[_.off];
                if (esc == 'u') {
                    if (_.off + 5 > _.buf.len) {
                        return _.fail("incomplete unicode escape", TokenError.InvalidEscape);
                    }
                    for (k of 1..5) {
                        if (!isHexDigit(_.buf[_.off + k])) {
                            return _.fail("invalid unicode escape hex digit", TokenError.InvalidEscape);
                        }
                    }
                    _.off += 5;
                    _.position.column += 5;
                } else if (isValidSimpleEscape(esc)) {
                    _.off += 1;
                    _.position.column += 1;
                } else {
                    return _.fail("invalid escape character", TokenError.InvalidEscape);
                }
                continue;
            }
            _.off += 1;
            _.position.column += 1;
        }
        return _.fail("unterminated string literal", TokenError.UnterminatedString);
    }

    fn scanBlockString(*_): TokenError!Kind {
        // Consume opening `"""`
        _.off += 3;
        _.position.column += 3;

        while (_.off < _.buf.len) {
            if (_.buf[_.off] == '\\' and _.off + 4 <= _.buf.len and std.mem.eql(u8, _.buf[_.off .. _.off + 4], "\\\"\"\"")) {
                _.off += 4;
                _.position.column += 4;
                continue;
            }
            if (_.off + 3 <= _.buf.len and std.mem.eql(u8, _.buf[_.off .. _.off + 3], "\"\"\"")) {
                _.off += 3;
                _.position.column += 3;
                return .BlockString;
            }
            const c = _.buf[_.off];
            if (c == '\r') {
                _.off += 1;
                if (_.off < _.buf.len and _.buf[_.off] == '\n') _.off += 1;
                _.position.line += 1;
                _.position.column = 1;
            } else if (c == '\n') {
                _.off += 1;
                _.position.line += 1;
                _.position.column = 1;
            } else {
                _.off += 1;
                _.position.column += 1;
            }
        }
        return _.fail("unterminated block string", TokenError.UnterminatedString);
    }

    /// Skips insignificant whitespace, commas, BOM, and `#` comments.
    pub fn skipWhitespace(*_) {
        while (_.off < _.buf.len) {
            const c = _.buf[_.off];
            if (c == ' ' or c == '\t' or c == ',') {
                _.off += 1;
                _.position.column += 1;
            } else if (c == '\r') {
                _.off += 1;
                if (_.off < _.buf.len and _.buf[_.off] == '\n') _.off += 1;
                _.position.line += 1;
                _.position.column = 1;
            } else if (c == '\n') {
                _.off += 1;
                _.position.line += 1;
                _.position.column = 1;
            } else if (c == '#') {
                _.off += 1;
                _.position.column += 1;
                while (_.off < _.buf.len and _.buf[_.off] != '\n' and _.buf[_.off] != '\r') {
                    _.off += 1;
                    _.position.column += 1;
                }
            } else if (c == 0xEF and _.off + 3 <= _.buf.len and _.buf[_.off + 1] == 0xBB and _.buf[_.off + 2] == 0xBF) {
                // UTF-8 BOM
                _.off += 3;
                _.position.column += 1;
            } else {
                break;
            }
        }
    }
}

pub fn isNameStart(c: u8): bool {
    return c == '_' or (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z');
}

pub fn isNameContinue(c: u8): bool {
    return isNameStart(c) or (c >= '0' and c <= '9');
}

pub fn isHexDigit(c: u8): bool {
    return (c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F');
}

fn isValidSimpleEscape(c: u8): bool {
    return c == '"' or c == '\\' or c == '/' or c == 'b' or c == 'f' or c == 'n' or c == 'r' or c == 't';
}

pub fn checkInt(value: []const u8): bool {
    if (value.len == 0) return false;
    if (std.mem.eql(u8, value, "0") or std.mem.eql(u8, value, "-0")) return true;
    if (std.mem.eql(u8, value, "-")) return false;
    if (value[0] == '0') return false;
    if (value.len >= 2 and value[0] == '-' and value[1] == '0') return false;
    let i: usize = if (value[0] == '-') 1 else 0;
    if (i >= value.len) return false;
    while (i < value.len) : (i += 1) {
        if (value[i] < '0' or value[i] > '9') return false;
    }
    return true;
}

fn checkDec(value: []const u8): bool {
    if (value.len == 0) return false;
    for (c of value) {
        if (c < '0' or c > '9') return false;
    }
    return true;
}

fn checkExp(value: []const u8): bool {
    if (value.len == 0) return false;
    let i: usize = 0;
    if (value[0] == '-' or value[0] == '+') {
        i = 1;
        if (value.len == 1) return false;
    }
    while (i < value.len) : (i += 1) {
        if (value[i] < '0' or value[i] > '9') return false;
    }
    return true;
}

pub fn checkFloat(value: []const u8, exponent: usize?, real: usize?): bool {
    if (e := exponent) {
        if (r := real) {
            if (e < r) return false;
            return checkInt(value[0..r]) and checkDec(value[r + 1 .. e]) and checkExp(value[e + 1 ..]);
        }
        return checkInt(value[0..e]) and checkExp(value[e + 1 ..]);
    }
    if (r := real) {
        return checkInt(value[0..r]) and checkDec(value[r + 1 ..]);
    }
    return false;
}
