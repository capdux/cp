// tokenizer.cp — Zero-dependency SQL lexer
// 1:1 port of `crates.io/sqlformat@0.5.1/src/tokenizer.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    Dialect,
    FormatOptions,
    PlaceholderKey,
    Token,
    TokenKind,
} from "./types.cp";
import {
    isAsciiSpace,
    isAsciiAlnum,
    isAsciiDigit,
    isWordByte,
    toAsciiUpper,
    eqIgnoreAsciiCase,
    startsWithIgnoreAsciiCase,
    matchKeywordPattern,
    matchFirstKeyword,
    TOP_LEVEL_KEYWORDS,
    JOIN_KEYWORDS,
    NEWLINE_AFTER_KEYWORDS,
    NEWLINE_RESERVED_KEYWORDS,
    TOP_LEVEL_NO_INDENT_KEYWORDS,
    PLAIN_RESERVED_TWO_KEYWORDS,
    PLAIN_RESERVED_ONE_KEYWORDS,
} from "./keywords.cp";

/// Tokenize a SQL query string into a `std.ArrayList(Token)`.
/// Caller owns the returned list and any owned placeholder key strings (free via `freeTokens`).
pub fn tokenize(
    alloc: std.mem.Allocator,
    input: []const u8,
    named_placeholders: bool,
    options: FormatOptions,
): !std.ArrayList(Token) {
    let mut_tokens = std.ArrayList(Token).empty;
    let mut_rest = input;

    let mut_last_non_ws: Token? = null;
    let mut_last_reserved: Token? = null;
    let mut_last_top_level: Token? = null;

    if (ws := getWhitespaceToken(&mut_rest)) {
        try mut_tokens.append(alloc, ws);
    }

    while (mut_rest.len > 0) {
        const tok_opt = try getNextToken(
            alloc,
            &mut_rest,
            mut_last_non_ws,
            mut_last_reserved,
            mut_last_top_level,
            named_placeholders,
            options.dialect,
        );
        if (tok_opt == null) { break; }
        let mut_tok = tok_opt.?;

        if (mut_tok.kind == TokenKind.Reserved) {
            mut_last_reserved = mut_tok;
        } else if (mut_tok.kind == TokenKind.ReservedTopLevel) {
            mut_last_top_level = mut_tok;
        } else if (mut_tok.kind == TokenKind.Join) {
            if (options.joins_as_top_level) {
                mut_tok.kind = TokenKind.ReservedTopLevel;
            } else {
                mut_tok.kind = TokenKind.ReservedNewline;
            }
        }

        if (mut_tok.kind != TokenKind.Whitespace) {
            mut_last_non_ws = mut_tok;
        }

        try mut_tokens.append(alloc, mut_tok);

        if (ws := getWhitespaceToken(&mut_rest)) {
            try mut_tokens.append(alloc, ws);
        }
    }

    return mut_tokens;
}

/// Free all memory owned by a token list produced by `tokenize()`.
pub fn freeTokens(alloc: std.mem.Allocator, tokens: *std.ArrayList(Token)) {
    let mut_i: usize = 0;
    while (mut_i < tokens.items.len) {
        if (k := tokens.items[mut_i].key) {
            if (k.owned_name) {
                unsafe { alloc.free(k.name); }
            }
        }
        mut_i += 1;
    }
    tokens.deinit(alloc);
}

fn getNextToken(
    alloc: std.mem.Allocator,
    input: *[]const u8,
    previous_token: Token?,
    last_reserved_token: Token?,
    last_top_level_token: Token?,
    named_placeholders: bool,
    dialect: Dialect,
): !Token? {
    if (input.*.len == 0) { return null; }

    if (t := getCommentToken(input)) { return t; }
    if (t := getTypeSpecifierToken(input, previous_token)) { return t; }
    if (t := getStringToken(input, dialect)) { return t; }
    if (t := getOpenParenToken(input, dialect)) { return t; }
    if (t := getCloseParenToken(input, dialect)) { return t; }
    if (t := getNumberToken(input)) { return t; }
    if (t := getReservedWordToken(input, previous_token, last_reserved_token, last_top_level_token)) {
        return t;
    }
    if (t := getOperatorToken(input)) { return t; }
    if (t := try getPlaceholderToken(alloc, input, named_placeholders, dialect)) { return t; }
    if (t := getWordToken(input)) { return t; }
    return getAnyOtherChar(input);
}

fn getWhitespaceToken(input: *[]const u8): Token? {
    const s = input.*;
    let mut_i: usize = 0;
    while (mut_i < s.len && isAsciiSpace(s[mut_i])) {
        mut_i += 1;
    }
    if (mut_i == 0) { return null; }
    const tok = s[0..mut_i];
    input.* = s[mut_i..s.len];
    return Token.simple(TokenKind.Whitespace, tok);
}

fn getCommentToken(input: *[]const u8): Token? {
    const s = input.*;
    if (s.len == 0) { return null; }

    // `# ...` line comment
    if (s[0] == '#') {
        let mut_i: usize = 1;
        while (mut_i < s.len && s[mut_i] != '\n' && s[mut_i] != '\r') {
            mut_i += 1;
        }
        const tok = s[0..mut_i];
        input.* = s[mut_i..s.len];
        return Token.simple(TokenKind.LineComment, tok);
    }

    // `-- ...` line comment
    if (s.len >= 2 && s[0] == '-' && s[1] == '-') {
        let mut_i: usize = 2;
        while (mut_i < s.len && s[mut_i] != '\n' && s[mut_i] != '\r') {
            mut_i += 1;
        }
        const tok = s[0..mut_i];
        input.* = s[mut_i..s.len];
        return Token.simple(TokenKind.LineComment, tok);
    }

    // `/* ... */` block comment
    if (s.len >= 2 && s[0] == '/' && s[1] == '*') {
        let mut_i: usize = 2;
        while (mut_i + 1 < s.len) {
            if (s[mut_i] == '*' && s[mut_i + 1] == '/') {
                const end = mut_i + 2;
                const tok = s[0..end];
                input.* = s[end..s.len];
                return Token.simple(TokenKind.BlockComment, tok);
            }
            mut_i += 1;
        }
        // Unterminated block comment consumes rest of input
        input.* = "";
        return Token.simple(TokenKind.BlockComment, s);
    }

    return null;
}

fn getTypeSpecifierToken(input: *[]const u8, previous_token: Token?): Token? {
    if (prev := previous_token) {
        const allowed = prev.kind == TokenKind.CloseParen
            || prev.kind == TokenKind.Placeholder
            || prev.kind == TokenKind.Reserved
            || prev.kind == TokenKind.String
            || prev.kind == TokenKind.Number
            || prev.kind == TokenKind.TypeSpecifier
            || prev.kind == TokenKind.Word;
        if (!allowed) { return null; }
    }
    const s = input.*;
    if (s.len >= 2) {
        if ((s[0] == ':' && s[1] == ':') || (s[0] == '[' && s[1] == ']')) {
            const tok = s[0..2];
            input.* = s[2..s.len];
            return Token.simple(TokenKind.TypeSpecifier, tok);
        }
    }
    return null;
}

/// Scan from `start_idx` until an unescaped `desired` byte is found (consuming it too).
/// `esc1` and `esc2` are optional escape prefix bytes (pass 0 for none).
fn scanEscapedString(s: []const u8, start_idx: usize, desired: u8, esc1: u8, esc2: u8): usize? {
    let mut_i = start_idx;
    while (mut_i < s.len) {
        const ch = s[mut_i];
        if (mut_i + 1 < s.len && s[mut_i + 1] == desired) {
            if ((esc1 != 0 && ch == esc1) || (esc2 != 0 && ch == esc2)) {
                mut_i += 2;
                continue;
            }
        }
        if (ch == desired) {
            return mut_i + 1;
        }
        mut_i += 1;
    }
    return null;
}

fn getStringToken(input: *[]const u8, dialect: Dialect): Token? {
    const s = input.*;
    if (s.len == 0) { return null; }
    const c0 = s[0];

    if (c0 == '`') {
        if (end := scanEscapedString(s, 1, '`', '`', 0)) {
            input.* = s[end..s.len];
            return Token.simple(TokenKind.String, s[0..end]);
        }
        return null;
    }
    if (c0 == '[' && dialect == Dialect.SQLServer) {
        if (end := scanEscapedString(s, 1, ']', ']', 0)) {
            input.* = s[end..s.len];
            return Token.simple(TokenKind.String, s[0..end]);
        }
        return null;
    }
    if (c0 == '"') {
        if (end := scanEscapedString(s, 1, '"', '"', '\\')) {
            input.* = s[end..s.len];
            return Token.simple(TokenKind.String, s[0..end]);
        }
        return null;
    }
    if (c0 == '\'') {
        if (end := scanEscapedString(s, 1, '\'', '\'', '\\')) {
            input.* = s[end..s.len];
            return Token.simple(TokenKind.String, s[0..end]);
        }
        return null;
    }
    if ((c0 == 'N' || c0 == 'E') && s.len >= 2 && s[1] == '\'') {
        if (end := scanEscapedString(s, 2, '\'', '\'', '\\')) {
            input.* = s[end..s.len];
            return Token.simple(TokenKind.String, s[0..end]);
        }
        return null;
    }
    if ((c0 == 'x' || c0 == 'X') && s.len >= 2 && s[1] == '\'') {
        if (end := scanEscapedString(s, 2, '\'', 0, 0)) {
            input.* = s[end..s.len];
            return Token.simple(TokenKind.String, s[0..end]);
        }
        return null;
    }
    return null;
}

fn getPlaceholderStringSpan(s: []const u8, dialect: Dialect): usize? {
    if (s.len == 0) { return null; }
    const c0 = s[0];
    if (c0 == '`') {
        return scanEscapedString(s, 1, '`', '`', 0);
    }
    if (c0 == '[' && dialect == Dialect.SQLServer) {
        return scanEscapedString(s, 1, ']', ']', 0);
    }
    if (c0 == '"') {
        return scanEscapedString(s, 1, '"', '\\', 0);
    }
    if (c0 == '\'') {
        return scanEscapedString(s, 1, '\'', '\\', 0);
    }
    if (c0 == 'N' && s.len >= 2 && s[1] == '\'') {
        return scanEscapedString(s, 2, '\'', '\\', 0);
    }
    return null;
}

fn getOpenParenToken(input: *[]const u8, dialect: Dialect): Token? {
    const s = input.*;
    if (s.len == 0) { return null; }
    if (s[0] == '(' || (dialect == Dialect.PostgreSql && s[0] == '[')) {
        const tok = s[0..1];
        input.* = s[1..s.len];
        return Token.simple(TokenKind.OpenParen, tok);
    }
    if (matched := matchKeywordPattern(s, "CASE")) {
        const tok = s[0..matched];
        input.* = s[matched..s.len];
        return Token.simple(TokenKind.OpenParen, tok);
    }
    return null;
}

fn getCloseParenToken(input: *[]const u8, dialect: Dialect): Token? {
    const s = input.*;
    if (s.len == 0) { return null; }
    if (s[0] == ')' || (dialect == Dialect.PostgreSql && s[0] == ']')) {
        const tok = s[0..1];
        input.* = s[1..s.len];
        return Token.simple(TokenKind.CloseParen, tok);
    }
    if (matched := matchKeywordPattern(s, "END CASE")) {
        const tok = s[0..matched];
        input.* = s[matched..s.len];
        return Token.simple(TokenKind.CloseParen, tok);
    }
    if (matched := matchKeywordPattern(s, "END")) {
        const tok = s[0..matched];
        input.* = s[matched..s.len];
        return Token.simple(TokenKind.CloseParen, tok);
    }
    return null;
}

fn getNumberToken(input: *[]const u8): Token? {
    const s = input.*;
    if (s.len == 0) { return null; }
    let mut_i: usize = 0;
    if (s[0] == '-') {
        mut_i = 1;
    }
    if (mut_i >= s.len || !isAsciiDigit(s[mut_i])) {
        return null;
    }
    while (mut_i < s.len && isAsciiDigit(s[mut_i])) {
        mut_i += 1;
    }
    // Optional decimal part `.digits*`
    if (mut_i < s.len && s[mut_i] == '.') {
        mut_i += 1;
        while (mut_i < s.len && isAsciiDigit(s[mut_i])) {
            mut_i += 1;
        }
    }
    // Optional scientific notation `e[+-]?digits+`
    if (mut_i < s.len && s[mut_i] == 'e') {
        let mut_exp = mut_i + 1;
        if (mut_exp < s.len && (s[mut_exp] == '-' || s[mut_exp] == '+')) {
            mut_exp += 1;
        }
        const digit_start = mut_exp;
        while (mut_exp < s.len && isAsciiDigit(s[mut_exp])) {
            mut_exp += 1;
        }
        if (mut_exp > digit_start) {
            mut_i = mut_exp;
        }
    }
    const tok = s[0..mut_i];
    input.* = s[mut_i..s.len];
    return Token.simple(TokenKind.Number, tok);
}

fn getReservedWordToken(
    input: *[]const u8,
    previous_token: Token?,
    last_reserved_token: Token?,
    last_top_level_token: Token?,
): Token? {
    if (prev := previous_token) {
        if (std.mem.eql(u8, prev.value, ".")) {
            return null;
        }
    }
    const s = input.*;
    if (s.len == 0) { return null; }
    const c0 = s[0];
    const valid_start = (c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '$';
    if (!valid_start) { return null; }

    if (t := getTopLevelReservedToken(input, last_top_level_token)) { return t; }
    if (t := getNewlineAfterReservedToken(input)) { return t; }
    if (t := getNewlineReservedToken(input, last_reserved_token)) { return t; }
    if (t := getJoinToken(input)) { return t; }
    if (t := getTopLevelNoIndentToken(input)) { return t; }
    return getPlainReservedToken(input);
}

fn getTopLevelReservedToken(input: *[]const u8, last_top_level: Token?): Token? {
    const s = input.*;
    const matched_opt = matchFirstKeyword(s, TOP_LEVEL_KEYWORDS);
    if (matched_opt == null) { return null; }
    const matched = matched_opt.?;
    const tok = s[0..matched];
    input.* = s[matched..s.len];

    let mut_kind = TokenKind.ReservedTopLevel;
    const prev_alias: []const u8 = if (last_top_level != null) last_top_level.?.alias else "";
    if (eqIgnoreAsciiCase(tok, "EXCEPT") && eqIgnoreAsciiCase(prev_alias, "SELECT")) {
        mut_kind = TokenKind.Reserved;
    } else if (eqIgnoreAsciiCase(tok, "SET") && eqIgnoreAsciiCase(prev_alias, "UPDATE")) {
        mut_kind = TokenKind.ReservedNewlineAfter;
    } else if (eqIgnoreAsciiCase(tok, "USING")) {
        if (!eqIgnoreAsciiCase(prev_alias, "MERGE INTO") && !eqIgnoreAsciiCase(prev_alias, "DELETE FROM")) {
            mut_kind = TokenKind.Reserved;
        }
    }

    let mut_alias = tok;
    if (startsWithIgnoreAsciiCase(tok, "CREATE")) {
        mut_alias = "CREATE";
    } else if (startsWithIgnoreAsciiCase(tok, "SELECT")) {
        mut_alias = "SELECT";
    }

    return Token.withAlias(mut_kind, tok, mut_alias);
}

fn getJoinToken(input: *[]const u8): Token? {
    const s = input.*;
    const matched_opt = matchFirstKeyword(s, JOIN_KEYWORDS);
    if (matched_opt == null) { return null; }
    const matched = matched_opt.?;
    const tok = s[0..matched];
    input.* = s[matched..s.len];
    return Token.simple(TokenKind.Join, tok);
}

fn getNewlineAfterReservedToken(input: *[]const u8): Token? {
    const s = input.*;
    const matched_opt = matchFirstKeyword(s, NEWLINE_AFTER_KEYWORDS);
    if (matched_opt == null) { return null; }
    const matched = matched_opt.?;
    const tok = s[0..matched];
    input.* = s[matched..s.len];
    return Token.simple(TokenKind.ReservedNewlineAfter, tok);
}

fn getNewlineReservedToken(input: *[]const u8, last_reserved: Token?): Token? {
    const s = input.*;
    const matched_opt = matchFirstKeyword(s, NEWLINE_RESERVED_KEYWORDS);
    if (matched_opt == null) { return null; }
    const matched = matched_opt.?;
    const tok = s[0..matched];
    input.* = s[matched..s.len];

    let mut_kind = TokenKind.ReservedNewline;
    if (eqIgnoreAsciiCase(tok, "AND")) {
        if (prev := last_reserved) {
            if (eqIgnoreAsciiCase(prev.value, "BETWEEN")) {
                mut_kind = TokenKind.Reserved;
            }
        }
    }
    return Token.simple(mut_kind, tok);
}

fn getTopLevelNoIndentToken(input: *[]const u8): Token? {
    const s = input.*;
    const matched_opt = matchFirstKeyword(s, TOP_LEVEL_NO_INDENT_KEYWORDS);
    if (matched_opt == null) { return null; }
    const matched = matched_opt.?;
    const tok = s[0..matched];
    input.* = s[matched..s.len];
    return Token.simple(TokenKind.ReservedTopLevelNoIndent, tok);
}

fn getPlainReservedToken(input: *[]const u8): Token? {
    const s = input.*;
    if (matched2 := matchFirstKeyword(s, PLAIN_RESERVED_TWO_KEYWORDS)) {
        const tok = s[0..matched2];
        input.* = s[matched2..s.len];
        return Token.simple(TokenKind.Reserved, tok);
    }
    if (matched1 := matchFirstKeyword(s, PLAIN_RESERVED_ONE_KEYWORDS)) {
        const tok = s[0..matched1];
        input.* = s[matched1..s.len];
        return Token.simple(TokenKind.Reserved, tok);
    }
    return null;
}

fn isAllowedOperatorByte(b: u8): bool {
    return b == '!' || b == '<' || b == '>' || b == '=' || b == '|' || b == ':'
        || b == '-' || b == '~' || b == '*' || b == '&' || b == '@' || b == '^'
        || b == '?' || b == '#' || b == '/' || b == '%';
}

fn getOperatorToken(input: *[]const u8): Token? {
    const s = input.*;
    let mut_i: usize = 0;
    while (mut_i < s.len && mut_i < 5 && isAllowedOperatorByte(s[mut_i])) {
        mut_i += 1;
    }
    if (mut_i < 2) { return null; }
    const tok = s[0..mut_i];
    input.* = s[mut_i..s.len];
    return Token.simple(TokenKind.Operator, tok);
}

fn getPlaceholderToken(
    alloc: std.mem.Allocator,
    input: *[]const u8,
    named_placeholders: bool,
    dialect: Dialect,
): !Token? {
    if (named_placeholders) {
        if (t := getIdentNamedPlaceholderToken(input)) { return t; }
        if (t := try getStringNamedPlaceholderToken(alloc, input, dialect)) { return t; }
        if (t := getIndexedPlaceholderToken(input)) { return t; }
        if (t := getBracedNamedPlaceholderToken(input)) { return t; }
        return null;
    }
    if (t := getIndexedPlaceholderToken(input)) { return t; }
    if (t := getIdentNamedPlaceholderToken(input)) { return t; }
    if (t := try getStringNamedPlaceholderToken(alloc, input, dialect)) { return t; }
    if (t := getBracedNamedPlaceholderToken(input)) { return t; }
    return null;
}

fn parseUsizeDigits(s: []const u8): usize? {
    if (s.len == 0) { return null; }
    let mut_acc: usize = 0;
    let mut_i: usize = 0;
    while (mut_i < s.len) {
        if (!isAsciiDigit(s[mut_i])) { return null; }
        mut_acc = mut_acc * 10 + @as(usize, s[mut_i] - '0');
        mut_i += 1;
    }
    return mut_acc;
}

fn getIndexedPlaceholderToken(input: *[]const u8): Token? {
    const s = input.*;
    if (s.len == 0) { return null; }
    if ((s[0] == '?' || s[0] == '$') && s.len >= 2 && isAsciiDigit(s[1])) {
        let mut_i: usize = 1;
        while (mut_i < s.len && isAsciiDigit(s[mut_i])) {
            mut_i += 1;
        }
        const tok = s[0..mut_i];
        input.* = s[mut_i..s.len];
        let mut_key: PlaceholderKey? = null;
        if (idx := parseUsizeDigits(tok[1..tok.len])) {
            if (tok[0] == '$') {
                mut_key = PlaceholderKey.oneIndexed(idx);
            } else {
                mut_key = PlaceholderKey.zeroIndexed(idx);
            }
        }
        return Token.placeholder(tok, mut_key);
    }
    if (s[0] == '?') {
        const tok = s[0..1];
        input.* = s[1..s.len];
        return Token.placeholder(tok, null);
    }
    return null;
}

fn isIdentPlaceholderByte(b: u8): bool {
    return isAsciiAlnum(b) || b == '.' || b == '_' || b == '$' || b >= 0x80;
}

fn getIdentNamedPlaceholderToken(input: *[]const u8): Token? {
    const s = input.*;
    if (s.len < 2) { return null; }
    if (s[0] != '@' && s[0] != ':' && s[0] != '$') { return null; }
    if (!isIdentPlaceholderByte(s[1])) { return null; }
    let mut_i: usize = 1;
    while (mut_i < s.len && isIdentPlaceholderByte(s[mut_i])) {
        mut_i += 1;
    }
    const tok = s[0..mut_i];
    input.* = s[mut_i..s.len];
    return Token.placeholder(tok, PlaceholderKey.namedBorrowed(tok[1..tok.len]));
}

fn getBracedNamedPlaceholderToken(input: *[]const u8): Token? {
    const s = input.*;
    if (s.len < 3 || s[0] != '{') { return null; }
    let mut_i: usize = 1;
    while (mut_i < s.len && s[mut_i] != '}') {
        mut_i += 1;
    }
    if (mut_i == 1 || mut_i >= s.len) { return null; }
    const name = s[1..mut_i];
    const tok = s[0..(mut_i + 1)];
    input.* = s[(mut_i + 1)..s.len];
    return Token.placeholder(tok, PlaceholderKey.namedBorrowed(name));
}

fn getStringNamedPlaceholderToken(
    alloc: std.mem.Allocator,
    input: *[]const u8,
    dialect: Dialect,
): !Token? {
    const s = input.*;
    if (s.len < 3) { return null; }
    if (s[0] != '@' && s[0] != ':') { return null; }
    const span_opt = getPlaceholderStringSpan(s[1..s.len], dialect);
    if (span_opt == null) { return null; }
    const total = 1 + span_opt.?;
    const tok = s[0..total];
    input.* = s[total..s.len];

    const raw_inner = tok[2..(tok.len - 1)];
    const quote_ch = tok[tok.len - 1];
    // Unescape `\<quote>` -> `<quote>`
    let mut_buf = OwnedBytes.init(alloc);
    let mut_i: usize = 0;
    while (mut_i < raw_inner.len) {
        if (raw_inner[mut_i] == '\\' && mut_i + 1 < raw_inner.len && raw_inner[mut_i + 1] == quote_ch) {
            try mut_buf.appendByte(quote_ch);
            mut_i += 2;
        } else {
            try mut_buf.appendByte(raw_inner[mut_i]);
            mut_i += 1;
        }
    }
    const owned = try mut_buf.toOwnedSlice();
    return Token.placeholder(tok, PlaceholderKey.namedOwned(owned));
}

fn getWordToken(input: *[]const u8): Token? {
    const s = input.*;
    let mut_i: usize = 0;
    while (mut_i < s.len && isWordByte(s[mut_i])) {
        mut_i += 1;
    }
    if (mut_i == 0) { return null; }
    const tok = s[0..mut_i];
    input.* = s[mut_i..s.len];
    return Token.simple(TokenKind.Word, tok);
}

fn getAnyOtherChar(input: *[]const u8): Token? {
    const s = input.*;
    if (s.len == 0 || s[0] == '\n' || s[0] == '\r') { return null; }
    const tok = s[0..1];
    input.* = s[1..s.len];
    return Token.simple(TokenKind.Operator, tok);
}
