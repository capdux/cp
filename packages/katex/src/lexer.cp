// KaTeX TeX Lexer
// Ported from src/Lexer.ts
const std = @import("std");
import { SourceLocation } from "./sourceLocation.cp";
import { Token } from "./token.cp";
import { Settings } from "./settings.cp";
import { isAsciiAlpha, isWhitespace, decodeUtf8At } from "./utils.cp";

pub struct CatcodeEntry {
    ch: u8,
    code: u8,
}

pub struct Lexer {
    input: []const u8,
    settings: Settings,
    pos: usize = 0,
    catcodes: [128]u8 = DEFAULT_CATCODES,

    pub static fn init(input: []const u8, settings: Settings): Lexer {
        let lexer = Lexer{
            input: input,
            settings: settings,
            pos: 0,
            catcodes: DEFAULT_CATCODES,
        };
        lexer.catcodes['%'] = 14; // comment character
        lexer.catcodes['~'] = 13; // active character
        return lexer;
    }

    pub fn setCatcode(*_, ch: u8, code: u8) {
        if (ch < 128) {
            _.catcodes[ch] = code;
        }
    }

    pub fn getCatcode(ch: u8): u8 {
        if (ch < 128) return _.catcodes[ch];
        return 12;
    }

    pub fn isAtEnd(): bool {
        return _.pos >= _.input.len;
    }

    /// Lex the next TeX token from the input stream.
    pub fn lex(*_): !Token {
        const input = _.input;
        const len = input.len;

        while (true) {
            if (_.pos >= len) {
                return Token.init("EOF", SourceLocation.init(input, len, len));
            }

            const start = _.pos;
            const c = input[_.pos];

            // 1. Whitespace (spaces, tabs, newlines)
            if (isWhitespace(c)) {
                let newlineCount: usize = 0;
                while (_.pos < len && isWhitespace(input[_.pos])) {
                    if (input[_.pos] == '\n') {
                        newlineCount += 1;
                    } else if (input[_.pos] == '\r') {
                        newlineCount += 1;
                        if (_.pos + 1 < len && input[_.pos + 1] == '\n') {
                            _.pos += 1;
                        }
                    }
                    _.pos += 1;
                }
                if (newlineCount >= 2) {
                    // Blank line -> \par token in TeX
                    return Token.init("\\par", SourceLocation.init(input, start, _.pos));
                }
                return Token.init(" ", SourceLocation.init(input, start, _.pos));
            }

            // 2. Comment character (default '%', catcode 14)
            if (c < 128 && _.catcodes[c] == 14) {
                while (_.pos < len && input[_.pos] != '\n' && input[_.pos] != '\r') {
                    _.pos += 1;
                }
                // Consume trailing newline and leading spaces on next line
                if (_.pos < len && input[_.pos] == '\r') _.pos += 1;
                if (_.pos < len && input[_.pos] == '\n') _.pos += 1;
                while (_.pos < len && (input[_.pos] == ' ' || input[_.pos] == '\t')) {
                    _.pos += 1;
                }
                continue;
            }

            // 3. Control sequence starting with '\'
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= len) {
                    return Token.init("\\", SourceLocation.init(input, start, _.pos));
                }
                const next = input[_.pos];
                // Control word: \[a-zA-Z@]+ (note: @ allowed in internal KaTeX macros)
                if (isAsciiAlpha(next) || next == '@') {
                    while (_.pos < len && (isAsciiAlpha(input[_.pos]) || input[_.pos] == '@')) {
                        _.pos += 1;
                    }
                    const wordEnd = _.pos;
                    // TeX swallows spaces/tabs after a control word
                    while (_.pos < len && (input[_.pos] == ' ' || input[_.pos] == '\t')) {
                        _.pos += 1;
                    }
                    return Token.init(input[start..wordEnd], SourceLocation.init(input, start, _.pos));
                }
                // Control space: `\ ` or `\r`/`\n`/`\t`
                if (next == ' ' || next == '\t' || next == '\r' || next == '\n') {
                    _.pos += 1;
                    return Token.init("\\ ", SourceLocation.init(input, start, _.pos));
                }
                // Control symbol: \ followed by single non-letter (or UTF-8 char)
                const decoded = decodeUtf8At(input, _.pos);
                _.pos += if (decoded.byteLen > 0) decoded.byteLen else 1;
                return Token.init(input[start.._.pos], SourceLocation.init(input, start, _.pos));
            }

            // 4. Single ASCII or UTF-8 character (+ any following combining diacritical marks U+0300..U+036F)
            const decoded = decodeUtf8At(input, _.pos);
            _.pos += if (decoded.byteLen > 0) decoded.byteLen else 1;

            // Attach combining diacritical marks to base character if base is not a special char
            if (c != '{' && c != '}' && c != '^' && c != '_' && c != '&' && c != '$' && c != '#') {
                while (_.pos < len) {
                    const peek = decodeUtf8At(input, _.pos);
                    if (peek.codepoint >= 0x0300 && peek.codepoint <= 0x036F) {
                        _.pos += peek.byteLen;
                    } else {
                        break;
                    }
                }
            }

            return Token.init(input[start.._.pos], SourceLocation.init(input, start, _.pos));
        }
    }

    /// Lex a verbatim argument delimited by a specific character (for \verb).
    pub fn lexVerb(*_): !Token {
        const input = _.input;
        const len = input.len;
        if (_.pos >= len) {
            return error.UnexpectedEndOfInput;
        }
        const delim = input[_.pos];
        const start = _.pos;
        _.pos += 1;
        const bodyStart = _.pos;
        while (_.pos < len && input[_.pos] != delim) {
            if (input[_.pos] == '\n' || input[_.pos] == '\r') {
                return error.VerbEndedByNewline;
            }
            _.pos += 1;
        }
        if (_.pos >= len) {
            return error.UnterminatedVerb;
        }
        const bodyEnd = _.pos;
        _.pos += 1; // consume closing delimiter
        return Token.init(input[bodyStart..bodyEnd], SourceLocation.init(input, start, _.pos));
    }
}

const DEFAULT_CATCODES: [128]u8 = [
    12, 12, 12, 12, 12, 12, 12, 12, 12, 10, 5,  12, 12, 5,  12, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
    10, 12, 12, 6,  3,  14, 4,  12, 12, 12, 12, 12, 12, 12, 12, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12,
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 12, 0,  12, 7,  8,
    12, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 1,  12, 2,  13, 12,
];
