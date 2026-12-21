// CSS Syntax Level 3 Tokenizer (port of css/syntax/tokenizer.ts)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub enum TokenType {
    StringToken,
    BadStringToken,
    LeftParenthesisToken,
    RightParenthesisToken,
    CommaToken,
    HashToken,
    DelimToken,
    AtKeywordToken,
    PrefixMatchToken,
    DashMatchToken,
    IncludeMatchToken,
    LeftCurlyBracketToken,
    RightCurlyBracketToken,
    SuffixMatchToken,
    SubstringMatchToken,
    DimensionToken,
    PercentageToken,
    NumberToken,
    Function,
    FunctionToken,
    IdentToken,
    ColumnToken,
    UrlToken,
    BadUrlToken,
    CDCToken,
    CDOToken,
    ColonToken,
    SemicolonToken,
    LeftSquareBracketToken,
    RightSquareBracketToken,
    UnicodeRangeToken,
    WhitespaceToken,
    EofToken,
}

pub const FLAG_UNRESTRICTED: u32 = 1 << 0;
pub const FLAG_ID: u32 = 1 << 1;
pub const FLAG_INTEGER: u32 = 1 << 2;
pub const FLAG_NUMBER: u32 = 1 << 3;

pub struct Token {
    pub kind: TokenType,
    pub value: []const u8 = "",
    pub number: f64 = 0.0,
    pub unit: []const u8 = "",
    pub flags: u32 = 0,
    pub start: u32 = 0,
    pub end: u32 = 0,
    pub owned_value: bool = false,
    pub owned_unit: bool = false,

    pub static fn simple(kind: TokenType): Token {
        return Token { kind: kind };
    }

    pub static fn eof(): Token {
        return Token { kind: TokenType.EofToken };
    }

    pub static fn delim(ch: []const u8): Token {
        return Token { kind: TokenType.DelimToken, value: ch };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_value && _.value.len > 0) {
            unsafe { alloc.free(_.value); }
            _.value = "";
            _.owned_value = false;
        }
        if (_.owned_unit && _.unit.len > 0) {
            unsafe { alloc.free(_.unit); }
            _.unit = "";
            _.owned_unit = false;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Token {
        let copy = Token {
            kind: _.kind,
            value: _.value,
            number: _.number,
            unit: _.unit,
            flags: _.flags,
            start: _.start,
            end: _.end,
            owned_value: false,
            owned_unit: false,
        };
        if (_.value.len > 0) {
            copy.value = try unsafe { alloc.dupe(u8, _.value) };
            copy.owned_value = true;
        } else {
            copy.owned_value = false;
        }
        if (_.unit.len > 0) {
            copy.unit = try unsafe { alloc.dupe(u8, _.unit) };
            copy.owned_unit = true;
        } else {
            copy.owned_unit = false;
        }
        return copy;
    }
}

pub fn isDigit(c: u32): bool {
    return c >= 0x0030 && c <= 0x0039;
}

pub fn isHex(c: u32): bool {
    return isDigit(c) || (c >= 0x0041 && c <= 0x0046) || (c >= 0x0061 && c <= 0x0066);
}

pub fn isUpperCaseLetter(c: u32): bool {
    return c >= 0x0041 && c <= 0x005A;
}

pub fn isLowerCaseLetter(c: u32): bool {
    return c >= 0x0061 && c <= 0x007A;
}

pub fn isLetter(c: u32): bool {
    return isUpperCaseLetter(c) || isLowerCaseLetter(c);
}

pub fn isNonASCIICodePoint(c: u32): bool {
    return c >= 0x0080 && c != EOF_CP;
}

pub fn isWhiteSpace(c: u32): bool {
    return c == 0x000A || c == 0x0009 || c == 0x0020;
}

pub fn isNameStartCodePoint(c: u32): bool {
    return isLetter(c) || isNonASCIICodePoint(c) || c == 0x005F;
}

pub fn isNameCodePoint(c: u32): bool {
    return isNameStartCodePoint(c) || isDigit(c) || c == 0x002D;
}

pub fn isNonPrintableCodePoint(c: u32): bool {
    return (c >= 0x0000 && c <= 0x0008) || c == 0x000B || (c >= 0x000E && c <= 0x001F) || c == 0x007F;
}

pub fn isValidEscape(c1: u32, c2: u32): bool {
    if (c1 != 0x005C) return false;
    return c2 != 0x000A;
}

pub fn isIdentifierStart(c1: u32, c2: u32, c3: u32): bool {
    if (c1 == 0x002D) {
        return isNameStartCodePoint(c2) || isValidEscape(c2, c3);
    }
    if (isNameStartCodePoint(c1)) {
        return true;
    }
    if (c1 == 0x005C) {
        return isValidEscape(c1, c2);
    }
    return false;
}

pub fn isNumberStart(c1: u32, c2: u32, c3: u32): bool {
    if (c1 == 0x002B || c1 == 0x002D) {
        if (isDigit(c2)) return true;
        if (c2 == 0x002E && isDigit(c3)) return true;
        return false;
    }
    if (c1 == 0x002E) {
        return isDigit(c2);
    }
    return isDigit(c1);
}

pub fn isSurrogateCodePoint(c: u32): bool {
    return c >= 0xD800 && c <= 0xDFFF;
}

pub fn appendCodePointUtf8(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u32): !void {
    const safe_cp: u21 = if (cp > 0x10FFFF || isSurrogateCodePoint(cp)) 0xFFFD else cp as u21;
    let buf: [4]u8 = [0; 4];
    const len = std.unicode.utf8Encode(safe_cp, &buf) catch {
        try out.appendSlice(alloc, "\xEF\xBF\xBD");
        return;
    };
    try out.appendSlice(alloc, buf[0..len]);
}

pub fn decodeUtf8ToCodePoints(alloc: std.mem.Allocator, input: []const u8): !std.ArrayListUnmanaged(u32) {
    let cps = std.ArrayListUnmanaged(u32).empty;
    errdefer cps.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        // Preprocess line endings per CSS Syntax §3.3
        if (b == '\r') {
            if (i + 1 < input.len && input[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
            try cps.append(alloc, 0x000A);
            continue;
        }
        if (b == 0x0C) {
            try cps.append(alloc, 0x000A);
            i += 1;
            continue;
        }
        if (b == 0x00) {
            try cps.append(alloc, 0xFFFD);
            i += 1;
            continue;
        }
        if (b < 0x80) {
            try cps.append(alloc, b as u32);
            i += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b) catch {
            try cps.append(alloc, 0xFFFD);
            i += 1;
            continue;
        };
        if (i + seq_len > input.len) {
            try cps.append(alloc, 0xFFFD);
            i += 1;
            continue;
        }
        const cp = std.unicode.utf8Decode(input[i .. i + seq_len]) catch {
            try cps.append(alloc, 0xFFFD);
            i += 1;
            continue;
        };
        try cps.append(alloc, cp as u32);
        i += seq_len;
    }
    return cps;
}

pub fn asciiEqualsIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
        i += 1;
    }
    return true;
}

pub fn hexDigitValue(c: u32): u32 {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 0;
}

pub const EOF_CP: u32 = 0xFFFFFFFF;

pub struct Tokenizer {
    pub input: std.ArrayListUnmanaged(u32),
    pub pos: usize,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): Tokenizer {
        return Tokenizer {
            input: std.ArrayListUnmanaged(u32).empty,
            pos: 0,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.input.deinit(_.alloc);
    }

    pub fn write(*_, chunk: []const u8): !void {
        let cps = try decodeUtf8ToCodePoints(_.alloc, chunk);
        defer cps.deinit(_.alloc);
        try _.input.appendSlice(_.alloc, cps.items);
    }

    pub fn read(*_): !std.ArrayListUnmanaged(Token) {
        let tokens = std.ArrayListUnmanaged(Token).empty;
        errdefer {
            for (t of tokens.items) {
                let mut_t = t;
                mut_t.deinit(_.alloc);
            }
            tokens.deinit(_.alloc);
        }
        while (true) {
            const token = try _.consumeToken();
            if (token.kind == TokenType.EofToken) {
                break;
            }
            try tokens.append(_.alloc, token);
        }
        return tokens;
    }

    fn peek(offset: usize): u32 {
        const idx = _.pos + offset;
        if (idx >= _.input.items.len) return EOF_CP;
        return _.input.items[idx];
    }

    fn consumeCodePoint(*_): u32 {
        if (_.pos >= _.input.items.len) return EOF_CP;
        const c = _.input.items[_.pos];
        _.pos += 1;
        return c;
    }

    fn reconsume(*_) {
        if (_.pos > 0) {
            _.pos -= 1;
        }
    }

    fn consumeComments(*_) {
        while (_.peek(0) == '/' && _.peek(1) == '*') {
            _.pos += 2;
            while (_.pos < _.input.items.len) {
                if (_.peek(0) == '*' && _.peek(1) == '/') {
                    _.pos += 2;
                    break;
                }
                _.pos += 1;
            }
        }
    }

    fn consumeToken(*_): !Token {
        _.consumeComments();
        const c = _.consumeCodePoint();
        if (c == EOF_CP) {
            return Token.eof();
        }
        if (isWhiteSpace(c)) {
            while (isWhiteSpace(_.peek(0))) {
                * = _.consumeCodePoint();
            }
            return Token.simple(TokenType.WhitespaceToken);
        }
        if (c == '"' || c == '\'') {
            return try _.consumeStringToken(c);
        }
        if (c == '#') {
            const c1 = _.peek(0);
            const c2 = _.peek(1);
            if (isNameCodePoint(c1) || isValidEscape(c1, c2)) {
                const flags = if (isIdentifierStart(c1, c2, _.peek(2))) FLAG_ID else FLAG_UNRESTRICTED;
                const val = try _.consumeName();
                return Token {
                    kind: TokenType.HashToken,
                    value: val,
                    flags: flags,
                    owned_value: true,
                };
            }
            return try _.makeDelimToken(c);
        }
        if (c == '$') {
            if (_.peek(0) == '=') {
                * = _.consumeCodePoint();
                return Token.simple(TokenType.SuffixMatchToken);
            }
            return try _.makeDelimToken(c);
        }
        if (c == '(') return Token.simple(TokenType.LeftParenthesisToken);
        if (c == ')') return Token.simple(TokenType.RightParenthesisToken);
        if (c == '*') {
            if (_.peek(0) == '=') {
                * = _.consumeCodePoint();
                return Token.simple(TokenType.SubstringMatchToken);
            }
            return try _.makeDelimToken(c);
        }
        if (c == '+') {
            if (isNumberStart(c, _.peek(0), _.peek(1))) {
                _.reconsume();
                return try _.consumeNumericToken();
            }
            return try _.makeDelimToken(c);
        }
        if (c == ',') return Token.simple(TokenType.CommaToken);
        if (c == '-') {
            const c1 = _.peek(0);
            const c2 = _.peek(1);
            if (isNumberStart(c, c1, c2)) {
                _.reconsume();
                return try _.consumeNumericToken();
            }
            if (c1 == '-' && c2 == '>') {
                _.pos += 2;
                return Token.simple(TokenType.CDCToken);
            }
            if (isIdentifierStart(c, c1, c2)) {
                _.reconsume();
                return try _.consumeIdentLikeToken();
            }
            return try _.makeDelimToken(c);
        }
        if (c == '.') {
            if (isNumberStart(c, _.peek(0), _.peek(1))) {
                _.reconsume();
                return try _.consumeNumericToken();
            }
            return try _.makeDelimToken(c);
        }
        if (c == ':') return Token.simple(TokenType.ColonToken);
        if (c == ';') return Token.simple(TokenType.SemicolonToken);
        if (c == '<') {
            if (_.peek(0) == '!' && _.peek(1) == '-' && _.peek(2) == '-') {
                _.pos += 3;
                return Token.simple(TokenType.CDOToken);
            }
            return try _.makeDelimToken(c);
        }
        if (c == '@') {
            if (isIdentifierStart(_.peek(0), _.peek(1), _.peek(2))) {
                const name = try _.consumeName();
                return Token {
                    kind: TokenType.AtKeywordToken,
                    value: name,
                    owned_value: true,
                };
            }
            return try _.makeDelimToken(c);
        }
        if (c == '[') return Token.simple(TokenType.LeftSquareBracketToken);
        if (c == '\\') {
            if (isValidEscape(c, _.peek(0))) {
                _.reconsume();
                return try _.consumeIdentLikeToken();
            }
            return try _.makeDelimToken(c);
        }
        if (c == ']') return Token.simple(TokenType.RightSquareBracketToken);
        if (c == '^') {
            if (_.peek(0) == '=') {
                * = _.consumeCodePoint();
                return Token.simple(TokenType.PrefixMatchToken);
            }
            return try _.makeDelimToken(c);
        }
        if (c == '{') return Token.simple(TokenType.LeftCurlyBracketToken);
        if (c == '}') return Token.simple(TokenType.RightCurlyBracketToken);
        if (c == 'U' || c == 'u') {
            if (_.peek(0) == '+' && (isHex(_.peek(1)) || _.peek(1) == '?')) {
                * = _.consumeCodePoint();
                return _.consumeUnicodeRangeToken();
            }
            _.reconsume();
            return try _.consumeIdentLikeToken();
        }
        if (c == '|') {
            if (_.peek(0) == '=') {
                * = _.consumeCodePoint();
                return Token.simple(TokenType.DashMatchToken);
            }
            if (_.peek(0) == '|') {
                * = _.consumeCodePoint();
                return Token.simple(TokenType.ColumnToken);
            }
            return try _.makeDelimToken(c);
        }
        if (c == '~') {
            if (_.peek(0) == '=') {
                * = _.consumeCodePoint();
                return Token.simple(TokenType.IncludeMatchToken);
            }
            return try _.makeDelimToken(c);
        }
        if (isDigit(c)) {
            _.reconsume();
            return try _.consumeNumericToken();
        }
        if (isNameStartCodePoint(c)) {
            _.reconsume();
            return try _.consumeIdentLikeToken();
        }
        return try _.makeDelimToken(c);
    }

    fn makeDelimToken(*_, c: u32): !Token {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(_.alloc);
        try appendCodePointUtf8(_.alloc, &out, c);
        return Token {
            kind: TokenType.DelimToken,
            value: try out.toOwnedSlice(_.alloc),
            owned_value: true,
        };
    }

    fn consumeEscapedCodePoint(*_): u32 {
        const c = _.consumeCodePoint();
        if (c == EOF_CP) return 0xFFFD;
        if (isHex(c)) {
            let val: u32 = hexDigitValue(c);
            let count: usize = 1;
            while (count < 6 && isHex(_.peek(0))) {
                val = (val << 4) | hexDigitValue(_.consumeCodePoint());
                count += 1;
            }
            if (isWhiteSpace(_.peek(0))) {
                * = _.consumeCodePoint();
            }
            if (val == 0 || isSurrogateCodePoint(val) || val > 0x10FFFF) {
                return 0xFFFD;
            }
            return val;
        }
        return c;
    }

    fn consumeName(*_): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(_.alloc);
        while (true) {
            const c = _.consumeCodePoint();
            if (c == EOF_CP) break;
            if (isNameCodePoint(c)) {
                try appendCodePointUtf8(_.alloc, &out, c);
            } else if (isValidEscape(c, _.peek(0))) {
                const esc = _.consumeEscapedCodePoint();
                try appendCodePointUtf8(_.alloc, &out, esc);
            } else {
                _.reconsume();
                break;
            }
        }
        return try out.toOwnedSlice(_.alloc);
    }

    fn consumeNumber(*_): !struct { value: f64, flags: u32 } {
        let repr = OwnedBytes.init(_.alloc);
        let flags: u32 = FLAG_INTEGER;

        const c0 = _.peek(0);
        if (c0 == '+' || c0 == '-') {
            try repr.appendByte(_.consumeCodePoint() as u8);
        }
        while (isDigit(_.peek(0))) {
            try repr.appendByte(_.consumeCodePoint() as u8);
        }
        if (_.peek(0) == '.' && isDigit(_.peek(1))) {
            flags = FLAG_NUMBER;
            try repr.appendByte(_.consumeCodePoint() as u8);
            while (isDigit(_.peek(0))) {
                try repr.appendByte(_.consumeCodePoint() as u8);
            }
        }
        const e0 = _.peek(0);
        if (e0 == 'E' || e0 == 'e') {
            const e1 = _.peek(1);
            const e2 = _.peek(2);
            if (((e1 == '+' || e1 == '-') && isDigit(e2)) || isDigit(e1)) {
                flags = FLAG_NUMBER;
                try repr.appendByte(_.consumeCodePoint() as u8);
                if (e1 == '+' || e1 == '-') {
                    try repr.appendByte(_.consumeCodePoint() as u8);
                }
                while (isDigit(_.peek(0))) {
                    try repr.appendByte(_.consumeCodePoint() as u8);
                }
            }
        }
        const parsed = std.fmt.parseFloat(f64, repr.items) catch 0.0;
        return .{ value: parsed, flags: flags };
    }

    fn consumeNumericToken(*_): !Token {
        const num = try _.consumeNumber();
        const c1 = _.peek(0);
        const c2 = _.peek(1);
        const c3 = _.peek(2);
        if (isIdentifierStart(c1, c2, c3)) {
            const unit = try _.consumeName();
            return Token {
                kind: TokenType.DimensionToken,
                number: num.value,
                unit: unit,
                flags: num.flags,
                owned_unit: true,
            };
        }
        if (c1 == '%') {
            * = _.consumeCodePoint();
            return Token {
                kind: TokenType.PercentageToken,
                number: num.value,
                flags: num.flags,
            };
        }
        return Token {
            kind: TokenType.NumberToken,
            number: num.value,
            flags: num.flags,
        };
    }

    fn consumeStringToken(*_, ending: u32): !Token {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(_.alloc);
        while (true) {
            const c = _.consumeCodePoint();
            if (c == EOF_CP || c == ending) {
                return Token {
                    kind: TokenType.StringToken,
                    value: try out.toOwnedSlice(_.alloc),
                    owned_value: true,
                };
            }
            if (c == 0x000A) {
                _.reconsume();
                out.deinit(_.alloc);
                return Token.simple(TokenType.BadStringToken);
            }
            if (c == '\\') {
                const next = _.peek(0);
                if (next == EOF_CP) continue;
                if (next == 0x000A) {
                    * = _.consumeCodePoint();
                    continue;
                }
                const esc = _.consumeEscapedCodePoint();
                try appendCodePointUtf8(_.alloc, &out, esc);
                continue;
            }
            try appendCodePointUtf8(_.alloc, &out, c);
        }
    }

    fn consumeIdentLikeToken(*_): !Token {
        const name = try _.consumeName();
        errdefer { unsafe { _.alloc.free(name); } }
        if (asciiEqualsIgnoreCase(name, "url") && _.peek(0) == '(') {
            * = _.consumeCodePoint();
            while (isWhiteSpace(_.peek(0)) && isWhiteSpace(_.peek(1))) {
                * = _.consumeCodePoint();
            }
            const next = _.peek(0);
            const next2 = _.peek(1);
            if (next == '"' || next == '\'' || (isWhiteSpace(next) && (next2 == '"' || next2 == '\''))) {
                return Token {
                    kind: TokenType.FunctionToken,
                    value: name,
                    owned_value: true,
                };
            }
            unsafe { _.alloc.free(name); }
            return try _.consumeUrlToken();
        }
        if (_.peek(0) == '(') {
            * = _.consumeCodePoint();
            return Token {
                kind: TokenType.FunctionToken,
                value: name,
                owned_value: true,
            };
        }
        return Token {
            kind: TokenType.IdentToken,
            value: name,
            owned_value: true,
        };
    }

    fn consumeUrlToken(*_): !Token {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(_.alloc);
        while (isWhiteSpace(_.peek(0))) {
            * = _.consumeCodePoint();
        }
        if (_.peek(0) == EOF_CP) {
            return Token {
                kind: TokenType.UrlToken,
                value: try out.toOwnedSlice(_.alloc),
                owned_value: true,
            };
        }
        while (true) {
            const c = _.consumeCodePoint();
            if (c == EOF_CP || c == ')') {
                return Token {
                    kind: TokenType.UrlToken,
                    value: try out.toOwnedSlice(_.alloc),
                    owned_value: true,
                };
            }
            if (isWhiteSpace(c)) {
                while (isWhiteSpace(_.peek(0))) {
                    * = _.consumeCodePoint();
                }
                const end_c = _.consumeCodePoint();
                if (end_c == ')' || end_c == EOF_CP) {
                    return Token {
                        kind: TokenType.UrlToken,
                        value: try out.toOwnedSlice(_.alloc),
                        owned_value: true,
                    };
                }
                _.consumeBadUrlRemnants();
                out.deinit(_.alloc);
                return Token.simple(TokenType.BadUrlToken);
            }
            if (c == '"' || c == '\'' || c == '(' || isNonPrintableCodePoint(c)) {
                _.consumeBadUrlRemnants();
                out.deinit(_.alloc);
                return Token.simple(TokenType.BadUrlToken);
            }
            if (c == '\\') {
                if (isValidEscape(c, _.peek(0))) {
                    const esc = _.consumeEscapedCodePoint();
                    try appendCodePointUtf8(_.alloc, &out, esc);
                    continue;
                }
                _.consumeBadUrlRemnants();
                out.deinit(_.alloc);
                return Token.simple(TokenType.BadUrlToken);
            }
            try appendCodePointUtf8(_.alloc, &out, c);
        }
    }

    fn consumeBadUrlRemnants(*_) {
        while (true) {
            const c = _.consumeCodePoint();
            if (c == ')' || c == EOF_CP) return;
            if (isValidEscape(c, _.peek(0))) {
                * = _.consumeEscapedCodePoint();
            }
        }
    }

    fn consumeUnicodeRangeToken(*_): Token {
        let start_val: u32 = 0;
        let end_val: u32 = 0;
        let count: usize = 0;
        let q_count: usize = 0;
        while (count < 6 && isHex(_.peek(0))) {
            start_val = (start_val << 4) | hexDigitValue(_.consumeCodePoint());
            count += 1;
        }
        end_val = start_val;
        while (count + q_count < 6 && _.peek(0) == '?') {
            * = _.consumeCodePoint();
            start_val = start_val << 4;
            end_val = (end_val << 4) | 0xF;
            q_count += 1;
        }
        if (q_count == 0 && _.peek(0) == '-' && isHex(_.peek(1))) {
            * = _.consumeCodePoint();
            end_val = 0;
            let ecount: usize = 0;
            while (ecount < 6 && isHex(_.peek(0))) {
                end_val = (end_val << 4) | hexDigitValue(_.consumeCodePoint());
                ecount += 1;
            }
        }
        return Token {
            kind: TokenType.UnicodeRangeToken,
            start: start_val,
            end: end_val,
        };
    }
}
