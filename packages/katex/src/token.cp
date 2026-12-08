// KaTeX Token
// Ported from src/Token.ts
const std = @import("std");
import { SourceLocation } from "./sourceLocation.cp";

pub struct Token {
    text: []const u8 = "",
    loc: SourceLocation? = null,
    noexpand: bool = false,
    treatAsRelax: bool = false,

    pub static fn init(text: []const u8, loc: SourceLocation?): Token {
        return Token{
            text: text,
            loc: loc,
            noexpand: false,
            treatAsRelax: false,
        };
    }

    pub static fn eof(input: []const u8): Token {
        return Token{
            text: "EOF",
            loc: SourceLocation.init(input, input.len, input.len),
            noexpand: false,
            treatAsRelax: false,
        };
    }

    /// Given a pair of tokens (this and endToken), compute a Token encompassing
    /// the whole input range enclosed by these two.
    pub fn range(endToken: Token, text: []const u8): Token {
        return Token{
            text: text,
            loc: SourceLocation.range(_.loc, endToken.loc),
            noexpand: false,
            treatAsRelax: false,
        };
    }

    pub fn isEof(): bool {
        return std.mem.eql(u8, _.text, "EOF");
    }

    pub fn isSpace(): bool {
        return std.mem.eql(u8, _.text, " ");
    }

    pub fn isControlSequence(): bool {
        return _.text.len > 0 && _.text[0] == '\\';
    }

    pub fn isOpenBrace(): bool {
        return std.mem.eql(u8, _.text, "{");
    }

    pub fn isCloseBrace(): bool {
        return std.mem.eql(u8, _.text, "}");
    }

    pub fn eqlText(s: []const u8): bool {
        return std.mem.eql(u8, _.text, s);
    }
}
