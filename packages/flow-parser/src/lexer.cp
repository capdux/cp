// flow-parser/src/lexer.cp — Full JavaScript, Flow, and JSX Lexer
const std = @import("std");
import {
    Comment,
    CommentType,
    ParseError,
    Position,
    Range,
    SourceLocation,
    Token,
    TokenType,
} from "./types.cp";
import { isReservedWord } from "./utils.cp";

pub struct LexResult {
    pub tokens: []Token,
    pub comments: []Comment,
    pub errors: []ParseError,
    pub interpreter: ([]const u8)? = null,
    pub interpreterLoc: SourceLocation = SourceLocation.default(),
    pub interpreterRange: Range = Range{ start: 0, end: 0 },
}

pub struct Lexer {
    pub alloc: std.mem.Allocator,
    pub source: []const u8,
    pub sourceFilename: ([]const u8)? = null,
    pub pos: usize = 0,
    pub line: u32 = 1,
    pub column: u32 = 0,
    pub lineStart: usize = 0,
    pub tokens: std.ArrayListUnmanaged(Token) = std.ArrayListUnmanaged(Token).empty,
    pub comments: std.ArrayListUnmanaged(Comment) = std.ArrayListUnmanaged(Comment).empty,
    pub errors: std.ArrayListUnmanaged(ParseError) = std.ArrayListUnmanaged(ParseError).empty,
    pub interpreter: ([]const u8)? = null,
    pub interpreterLoc: SourceLocation = SourceLocation.default(),
    pub interpreterRange: Range = Range{ start: 0, end: 0 },
    pub braceDepthStack: std.ArrayListUnmanaged(u32) = std.ArrayListUnmanaged(u32).empty,
    pub currentBraceDepth: u32 = 0,
    pub hadLineTerminator: bool = false,

    pub static fn init(alloc: std.mem.Allocator, source: []const u8, sourceFilename: ([]const u8)?): Lexer {
        return Lexer{
            alloc: alloc,
            source: source,
            sourceFilename: sourceFilename,
        };
    }

    pub fn curPos(): Position {
        return Position{ line: _.line, column: _.column };
    }

    pub fn isEof(): bool {
        return _.pos >= _.source.len;
    }

    pub fn peek(): u8 {
        if (_.pos >= _.source.len) return 0;
        return _.source[_.pos];
    }

    pub fn peekAt(offset: usize): u8 {
        const idx = _.pos + offset;
        if (idx >= _.source.len) return 0;
        return _.source[idx];
    }

    pub fn advance(*_): u8 {
        if (_.pos >= _.source.len) return 0;
        const ch = _.source[_.pos];
        _.pos += 1;
        if (ch == '\n') {
            _.line += 1;
            _.column = 0;
            _.lineStart = _.pos;
        } else if (ch == '\r') {
            if (_.pos < _.source.len && _.source[_.pos] == '\n') {
                _.pos += 1;
            }
            _.line += 1;
            _.column = 0;
            _.lineStart = _.pos;
        } else {
            _.column += 1;
        }
        return ch;
    }

    pub fn addError(*_, msg: []const u8, startPos: Position, startIdx: usize): !void {
        const loc = SourceLocation{
            start: startPos,
            end: _.curPos(),
            source: _.sourceFilename,
        };
        const rng = Range{
            start: @intCast(startIdx),
            end: @intCast(_.pos),
        };
        try _.errors.append(_.alloc, ParseError.init(msg, loc, rng));
    }

    pub fn emitToken(*_, kind: TokenType, value: []const u8, raw: []const u8, startPos: Position, startIdx: usize): !void {
        const loc = SourceLocation{
            start: startPos,
            end: _.curPos(),
            source: _.sourceFilename,
        };
        const rng = Range{
            start: @intCast(startIdx),
            end: @intCast(_.pos),
        };
        try _.tokens.append(_.alloc, Token.init(kind, value, raw, loc, rng, _.hadLineTerminator));
        _.hadLineTerminator = false;
    }

    pub fn scanShebang(*_) {
        if (_.pos == 0 && _.source.len >= 2 && _.source[0] == '#' && _.source[1] == '!') {
            const startPos = _.curPos();
            const startIdx = _.pos;
            * = _.advance(); // '#'
            * = _.advance(); // '!'
            const valStart = _.pos;
            while (!_.isEof() && _.peek() != '\n' && _.peek() != '\r') {
                * = _.advance();
            }
            const valEnd = _.pos;
            _.interpreter = _.source[valStart..valEnd];
            _.interpreterLoc = SourceLocation{
                start: startPos,
                end: _.curPos(),
                source: _.sourceFilename,
            };
            _.interpreterRange = Range{
                start: @intCast(startIdx),
                end: @intCast(_.pos),
            };
            if (!_.isEof()) {
                * = _.advance();
                _.hadLineTerminator = true;
            }
        }
    }

    pub fn skipWhitespaceAndComments(*_): !void {
        while (!_.isEof()) {
            const ch = _.peek();
            if (ch == ' ' || ch == '\t' || ch == 0x0b || ch == 0x0c) {
                * = _.advance();
                continue;
            }
            if (ch == '\n' || ch == '\r') {
                * = _.advance();
                _.hadLineTerminator = true;
                continue;
            }
            if (ch == '/' && _.peekAt(1) == '/') {
                try _.scanLineComment();
                continue;
            }
            if (ch == '/' && _.peekAt(1) == '*') {
                try _.scanBlockComment();
                continue;
            }
            // UTF-8 BOM (EF BB BF)
            if (ch == 0xef && _.peekAt(1) == 0xbb && _.peekAt(2) == 0xbf) {
                * = _.advance();
                * = _.advance();
                * = _.advance();
                continue;
            }
            break;
        }
    }

    pub fn scanLineComment(*_): !void {
        const startPos = _.curPos();
        const startIdx = _.pos;
        * = _.advance(); // '/'
        * = _.advance(); // '/'
        const valStart = _.pos;
        while (!_.isEof() && _.peek() != '\n' && _.peek() != '\r') {
            * = _.advance();
        }
        const valEnd = _.pos;
        const loc = SourceLocation{
            start: startPos,
            end: _.curPos(),
            source: _.sourceFilename,
        };
        const rng = Range{
            start: @intCast(startIdx),
            end: @intCast(_.pos),
        };
        try _.comments.append(_.alloc, Comment.init(.Line, _.source[valStart..valEnd], loc, rng));
    }

    pub fn scanBlockComment(*_): !void {
        const startPos = _.curPos();
        const startIdx = _.pos;
        * = _.advance(); // '/'
        * = _.advance(); // '*'
        const valStart = _.pos;
        let closed = false;
        while (!_.isEof()) {
            const ch = _.peek();
            if (ch == '*' && _.peekAt(1) == '/') {
                const valEnd = _.pos;
                * = _.advance(); // '*'
                * = _.advance(); // '/'
                const loc = SourceLocation{
                    start: startPos,
                    end: _.curPos(),
                    source: _.sourceFilename,
                };
                const rng = Range{
                    start: @intCast(startIdx),
                    end: @intCast(_.pos),
                };
                try _.comments.append(_.alloc, Comment.init(.Block, _.source[valStart..valEnd], loc, rng));
                closed = true;
                break;
            }
            if (ch == '\n' || ch == '\r') {
                _.hadLineTerminator = true;
            }
            * = _.advance();
        }
        if (!closed) {
            try _.addError("Unterminated comment", startPos, startIdx);
        }
    }

    pub fn canStartRegex(): bool {
        if (_.tokens.items.len == 0) return true;
        const prev = _.tokens.items[_.tokens.items.len - 1];
        switch (prev.kind) {
            .Identifier, .Numeric, .BigInt, .String, .Boolean, .Null, .RegularExpression, .Template => return false,
            .Keyword => {
                if (std.mem.eql(u8, prev.value, "this") || std.mem.eql(u8, prev.value, "super")) {
                    return false;
                }
                return true;
            },
            .Punctuator => {
                if (std.mem.eql(u8, prev.value, ")") ||
                    std.mem.eql(u8, prev.value, "]") ||
                    std.mem.eql(u8, prev.value, "++") ||
                    std.mem.eql(u8, prev.value, "--") ||
                    (std.mem.eql(u8, prev.value, "<") && prev.range.end == _.pos) ||
                    _.peekAt(1) == '>')
                {
                    return false;
                }
                return true;
            },
            .JSXText => return false,
        }
    }

    pub fn scanRegex(*_): !void {
        const startPos = _.curPos();
        const startIdx = _.pos;
        * = _.advance(); // opening '/'
        let inClass = false;
        let closed = false;
        while (!_.isEof()) {
            const ch = _.peek();
            if (ch == '\n' || ch == '\r') {
                try _.addError("Unterminated regular expression", startPos, startIdx);
                break;
            }
            if (ch == '\\') {
                * = _.advance();
                if (!_.isEof()) * = _.advance();
                continue;
            }
            if (ch == '[') {
                inClass = true;
                * = _.advance();
                continue;
            }
            if (ch == ']') {
                inClass = false;
                * = _.advance();
                continue;
            }
            if (ch == '/' && !inClass) {
                * = _.advance();
                closed = true;
                break;
            }
            * = _.advance();
        }
        if (!closed) {
            try _.addError("Unterminated regular expression", startPos, startIdx);
        }
        while (!_.isEof() && isIdentContinue(_.peek())) {
            * = _.advance();
        }
        const raw = _.source[startIdx.._.pos];
        try _.emitToken(.RegularExpression, raw, raw, startPos, startIdx);
    }

    pub fn scanString(*_, quote: u8): !void {
        const startPos = _.curPos();
        const startIdx = _.pos;
        * = _.advance(); // opening quote
        let buf = std.ArrayListUnmanaged(u8).empty;
        let closed = false;
        while (!_.isEof()) {
            const ch = _.peek();
            if (ch == quote) {
                * = _.advance();
                closed = true;
                break;
            }
            if (ch == '\n' || ch == '\r') {
                try _.addError("Unterminated string literal", startPos, startIdx);
                break;
            }
            if (ch == '\\') {
                * = _.advance();
                if (_.isEof()) break;
                const esc = _.advance();
                switch (esc) {
                    'n' => try buf.append(_.alloc, '\n'),
                    'r' => try buf.append(_.alloc, '\r'),
                    't' => try buf.append(_.alloc, '\t'),
                    'b' => try buf.append(_.alloc, 0x08),
                    'f' => try buf.append(_.alloc, 0x0c),
                    'v' => try buf.append(_.alloc, 0x0b),
                    '0' => try buf.append(_.alloc, 0),
                    '\\' => try buf.append(_.alloc, '\\'),
                    '\'' => try buf.append(_.alloc, '\''),
                    '"' => try buf.append(_.alloc, '"'),
                    '\n', '\r' => {},
                    'x' => {
                        const val = _.scanHexDigits(2);
                        try buf.append(_.alloc, @intCast(val & 0xff));
                    },
                    'u' => {
                        const cp = _.scanUnicodeEscape();
                        let ubuf: [4]u8 = undefined;
                        if (cp <= 0x10ffff) {
                            const n = std.unicode.utf8Encode(@intCast(cp), &ubuf) catch 0;
                            if (n > 0) try buf.appendSlice(_.alloc, ubuf[0..n]);
                        }
                    },
                    else => try buf.append(_.alloc, esc),
                }
                continue;
            }
            try buf.append(_.alloc, _.advance());
        }
        if (!closed) {
            try _.addError("Unterminated string literal", startPos, startIdx);
        }
        const raw = _.source[startIdx.._.pos];
        const value = try buf.toOwnedSlice(_.alloc);
        try _.emitToken(.String, value, raw, startPos, startIdx);
    }

    pub fn scanHexDigits(*_, count: usize): u32 {
        let acc: u32 = 0;
        let i: usize = 0;
        while (i < count && !_.isEof()) {
            const d = hexVal(_.peek());
            if (d < 0) break;
            acc = (acc << 4) | @as(u32, @intCast(d));
            * = _.advance();
            i += 1;
        }
        return acc;
    }

    pub fn scanUnicodeEscape(*_): u32 {
        if (_.peek() == '{') {
            * = _.advance();
            let acc: u32 = 0;
            while (!_.isEof() && _.peek() != '}') {
                const d = hexVal(_.peek());
                if (d < 0) break;
                acc = (acc << 4) | @as(u32, @intCast(d));
                * = _.advance();
            }
            if (_.peek() == '}') * = _.advance();
            return acc;
        }
        return _.scanHexDigits(4);
    }

    pub fn scanTemplate(*_, isHead: bool): !void {
        const startPos = _.curPos();
        const startIdx = _.pos;
        * = _.advance(); // '`' or '}'
        let buf = std.ArrayListUnmanaged(u8).empty;
        let closed = false;
        while (!_.isEof()) {
            const ch = _.peek();
            if (ch == '`') {
                * = _.advance();
                closed = true;
                break;
            }
            if (ch == '$' && _.peekAt(1) == '{') {
                * = _.advance(); // '$'
                * = _.advance(); // '{'
                try _.braceDepthStack.append(_.alloc, _.currentBraceDepth);
                _.currentBraceDepth = 0;
                closed = true;
                break;
            }
            if (ch == '\\') {
                * = _.advance();
                if (_.isEof()) break;
                const esc = _.advance();
                switch (esc) {
                    'n' => try buf.append(_.alloc, '\n'),
                    'r' => try buf.append(_.alloc, '\r'),
                    't' => try buf.append(_.alloc, '\t'),
                    '\\' => try buf.append(_.alloc, '\\'),
                    '`' => try buf.append(_.alloc, '`'),
                    '$' => try buf.append(_.alloc, '$'),
                    else => try buf.append(_.alloc, esc),
                }
                continue;
            }
            try buf.append(_.alloc, _.advance());
        }
        if (!closed) {
            try _.addError("Unterminated template literal", startPos, startIdx);
        }
        * = isHead;
        const raw = _.source[startIdx.._.pos];
        const value = try buf.toOwnedSlice(_.alloc);
        try _.emitToken(.Template, value, raw, startPos, startIdx);
    }

    pub fn scanNumber(*_): !void {
        const startPos = _.curPos();
        const startIdx = _.pos;
        let isBigInt = false;

        if (_.peek() == '0' && (_.peekAt(1) == 'x' || _.peekAt(1) == 'X')) {
            * = _.advance();
            * = _.advance();
            while (!_.isEof() && (isHexDigit(_.peek()) || _.peek() == '_')) {
                * = _.advance();
            }
        } else if (_.peek() == '0' && (_.peekAt(1) == 'b' || _.peekAt(1) == 'B')) {
            * = _.advance();
            * = _.advance();
            while (!_.isEof() && (_.peek() == '0' || _.peek() == '1' || _.peek() == '_')) {
                * = _.advance();
            }
        } else if (_.peek() == '0' && (_.peekAt(1) == 'o' || _.peekAt(1) == 'O')) {
            * = _.advance();
            * = _.advance();
            while (!_.isEof() && ((_.peek() >= '0' && _.peek() <= '7') || _.peek() == '_')) {
                * = _.advance();
            }
        } else {
            while (!_.isEof() && (isDigit(_.peek()) || _.peek() == '_')) {
                * = _.advance();
            }
            if (_.peek() == '.' && _.peekAt(1) != '.') {
                * = _.advance();
                while (!_.isEof() && (isDigit(_.peek()) || _.peek() == '_')) {
                    * = _.advance();
                }
            }
            if (_.peek() == 'e' || _.peek() == 'E') {
                * = _.advance();
                if (_.peek() == '+' || _.peek() == '-') {
                    * = _.advance();
                }
                while (!_.isEof() && (isDigit(_.peek()) || _.peek() == '_')) {
                    * = _.advance();
                }
            }
        }

        if (_.peek() == 'n') {
            * = _.advance();
            isBigInt = true;
        }

        const raw = _.source[startIdx.._.pos];
        if (isBigInt) {
            try _.emitToken(.BigInt, raw, raw, startPos, startIdx);
        } else {
            try _.emitToken(.Numeric, raw, raw, startPos, startIdx);
        }
    }

    pub fn scanIdentifierOrKeyword(*_): !void {
        const startPos = _.curPos();
        const startIdx = _.pos;
        if (_.peek() == '#') {
            * = _.advance();
        }
        while (!_.isEof() && isIdentContinue(_.peek())) {
            * = _.advance();
        }
        const word = _.source[startIdx.._.pos];
        if (std.mem.eql(u8, word, "true") || std.mem.eql(u8, word, "false")) {
            try _.emitToken(.Boolean, word, word, startPos, startIdx);
        } else if (std.mem.eql(u8, word, "null")) {
            try _.emitToken(.Null, word, word, startPos, startIdx);
        } else if (isReservedWord(word)) {
            try _.emitToken(.Keyword, word, word, startPos, startIdx);
        } else {
            try _.emitToken(.Identifier, word, word, startPos, startIdx);
        }
    }

    pub fn scanPunctuator(*_): !void {
        const startPos = _.curPos();
        const startIdx = _.pos;
        const c0 = _.peek();
        const c1 = _.peekAt(1);
        const c2 = _.peekAt(2);
        const c3 = _.peekAt(3);

        // 4-char punctuator: >>>=
        if (c0 == '>' && c1 == '>' && c2 == '>' && c3 == '=') {
            * = _.advance();
            * = _.advance();
            * = _.advance();
            * = _.advance();
            const raw = _.source[startIdx.._.pos];
            try _.emitToken(.Punctuator, raw, raw, startPos, startIdx);
            return;
        }

        // 3-char punctuators
        if ((c0 == '=' && c1 == '=' && c2 == '=') ||
            (c0 == '!' && c1 == '=' && c2 == '=') ||
            (c0 == '>' && c1 == '>' && c2 == '>') ||
            (c0 == '>' && c1 == '>' && c2 == '=') ||
            (c0 == '<' && c1 == '<' && c2 == '=') ||
            (c0 == '*' && c1 == '*' && c2 == '=') ||
            (c0 == '&' && c1 == '&' && c2 == '=') ||
            (c0 == '|' && c1 == '|' && c2 == '=') ||
            (c0 == '?' && c1 == '?' && c2 == '=') ||
            (c0 == '.' && c1 == '.' && c2 == '.'))
        {
            * = _.advance();
            * = _.advance();
            * = _.advance();
            const raw = _.source[startIdx.._.pos];
            try _.emitToken(.Punctuator, raw, raw, startPos, startIdx);
            return;
        }

        // 2-char punctuators (including Flow exact object `{|` and `|}`)
        if ((c0 == '=' && c1 == '>') ||
            (c0 == '=' && c1 == '=') ||
            (c0 == '!' && c1 == '=') ||
            (c0 == '<' && c1 == '=') ||
            (c0 == '>' && c1 == '=') ||
            (c0 == '+' && c1 == '+') ||
            (c0 == '-' && c1 == '-') ||
            (c0 == '+' && c1 == '=') ||
            (c0 == '-' && c1 == '=') ||
            (c0 == '*' && c1 == '=') ||
            (c0 == '/' && c1 == '=') ||
            (c0 == '%' && c1 == '=') ||
            (c0 == '&' && c1 == '&') ||
            (c0 == '|' && c1 == '|') ||
            (c0 == '?' && c1 == '?') ||
            (c0 == '?' && c1 == '.' && !isDigit(c2)) ||
            (c0 == '*' && c1 == '*') ||
            (c0 == '<' && c1 == '<') ||
            (c0 == '>' && c1 == '>') ||
            (c0 == '&' && c1 == '=') ||
            (c0 == '|' && c1 == '=') ||
            (c0 == '^' && c1 == '=') ||
            (c0 == '{' && c1 == '|') ||
            (c0 == '|' && c1 == '}'))
        {
            * = _.advance();
            * = _.advance();
            const raw = _.source[startIdx.._.pos];
            if (std.mem.eql(u8, raw, "{|")) {
                _.currentBraceDepth += 1;
            } else if (std.mem.eql(u8, raw, "|}") && _.currentBraceDepth > 0) {
                _.currentBraceDepth -= 1;
            }
            try _.emitToken(.Punctuator, raw, raw, startPos, startIdx);
            return;
        }

        // Single-char punctuators
        if (c0 == '{') {
            _.currentBraceDepth += 1;
        } else if (c0 == '}') {
            if (_.currentBraceDepth == 0 && _.braceDepthStack.items.len > 0) {
                _.currentBraceDepth = _.braceDepthStack.pop().?;
                try _.scanTemplate(false);
                return;
            }
            if (_.currentBraceDepth > 0) {
                _.currentBraceDepth -= 1;
            }
        }
        * = _.advance();
        const raw = _.source[startIdx.._.pos];
        try _.emitToken(.Punctuator, raw, raw, startPos, startIdx);
    }

    pub fn tokenize(*_): !LexResult {
        _.scanShebang();
        while (!_.isEof()) {
            try _.skipWhitespaceAndComments();
            if (_.isEof()) break;
            const ch = _.peek();
            if (ch == '\'' || ch == '"') {
                try _.scanString(ch);
            } else if (ch == '`') {
                try _.scanTemplate(true);
            } else if (isDigit(ch) || (ch == '.' && isDigit(_.peekAt(1)))) {
                try _.scanNumber();
            } else if (ch == '#' && isIdentStart(_.peekAt(1))) {
                try _.scanIdentifierOrKeyword();
            } else if (isIdentStart(ch)) {
                try _.scanIdentifierOrKeyword();
            } else if (ch == '/' && _.canStartRegex()) {
                try _.scanRegex();
            } else {
                try _.scanPunctuator();
            }
        }
        return LexResult{
            .tokens = _.tokens.items,
            .comments = _.comments.items,
            .errors = _.errors.items,
            .interpreter = _.interpreter,
            .interpreterLoc = _.interpreterLoc,
            .interpreterRange = _.interpreterRange,
        };
    }
}

pub fn isDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

pub fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') ||
        (c >= 'a' && c <= 'f') ||
        (c >= 'A' && c <= 'F');
}

pub fn hexVal(c: u8): i32 {
    if (c >= '0' && c <= '9') return @as(i32, c - '0');
    if (c >= 'a' && c <= 'f') return @as(i32, c - 'a' + 10);
    if (c >= 'A' && c <= 'F') return @as(i32, c - 'A' + 10);
    return -1;
}

pub fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        c == '_' || c == '$' || c >= 0x80;
}

pub fn isIdentContinue(c: u8): bool {
    return isIdentStart(c) || isDigit(c);
}

pub fn parseNumberValue(raw: []const u8): f64 {
    let buf: [128]u8 = undefined;
    let len: usize = 0;
    for (c of raw) {
        if (c == '_' || c == 'n') continue;
        if (len < buf.len) {
            buf[len] = c;
            len += 1;
        }
    }
    const clean = buf[0..len];
    if (clean.len >= 2 && clean[0] == '0' && (clean[1] == 'x' || clean[1] == 'X')) {
        const v = std.fmt.parseInt(u64, clean[2..], 16) catch 0;
        return @floatFromInt(v);
    }
    if (clean.len >= 2 && clean[0] == '0' && (clean[1] == 'b' || clean[1] == 'B')) {
        const v = std.fmt.parseInt(u64, clean[2..], 2) catch 0;
        return @floatFromInt(v);
    }
    if (clean.len >= 2 && clean[0] == '0' && (clean[1] == 'o' || clean[1] == 'O')) {
        const v = std.fmt.parseInt(u64, clean[2..], 8) catch 0;
        return @floatFromInt(v);
    }
    return std.fmt.parseFloat(f64, clean) catch 0.0;
}
