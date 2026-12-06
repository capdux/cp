// Source: npm/strip-literal@4.0.0 (https://github.com/antfu/strip-literal, MIT) | Upstream LOC: 66 -> CP LOC: 551 (834.8%)

const std = @import("std");

/// Default fill byte used when stripping single-line and multi-line comments.
pub const FILL_COMMENT: u8 = ' ';

/// JavaScript token kinds matching `js-tokens` used by `strip-literal@4.0.0`.
pub enum TokenType {
    SingleLineComment,
    MultiLineComment,
    StringLiteral,
    NoSubstitutionTemplate,
    TemplateHead,
    TemplateMiddle,
    TemplateTail,
    RegularExpressionLiteral,
    IdentifierName,
    NumericLiteral,
    Punctuator,
    WhiteSpace,
    LineTerminatorSequence,
    Invalid,
}

/// A single JavaScript token slice into the source code.
pub struct Token {
    pub kind: TokenType,
    pub value: []const u8,
    pub closed: bool = true,
}

/// Optional predicate called with each literal body. Return `false` to skip stripping.
pub type FilterFn = *const fn ([]const u8) bool;

/// Options for `stripLiteral` and `stripLiteralDetailed`.
/// Mirrors `StripLiteralOptions` in npm `strip-literal@4.0.0`.
pub struct StripLiteralOptions {
    /// Fill the stripped literal with this single byte character (default `' '`).
    pub fillChar: u8 = ' ',
    /// Optional filter called for each literal body. Return `false` to preserve it.
    pub filter: FilterFn? = null,
}

/// Detailed result returned by `stripLiteralDetailed` / `stripLiteralJsTokens`.
pub struct StripLiteralDetailedResult {
    pub result: []u8,
    pub tokens: []Token,

    pub fn deinit(allocator: std.mem.Allocator) {
        allocator.free(_.result);
        allocator.free(_.tokens);
    }
}

fn isIdentStart(b: u8) -> bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_' || b == '$' || b >= 128;
}

fn isIdentPart(b: u8) -> bool {
    return isIdentStart(b) || (b >= '0' && b <= '9');
}

fn isDigit(b: u8) -> bool {
    return b >= '0' && b <= '9';
}

fn isHexDigit(b: u8) -> bool {
    return isDigit(b) || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F');
}

fn isSpace(b: u8) -> bool {
    return b == ' ' || b == '\t' || b == 0x0B || b == 0x0C;
}

fn isRegexPrecedingKeyword(word: []const u8) -> bool {
    return std.mem.eql(u8, word, "return")
        || std.mem.eql(u8, word, "case")
        || std.mem.eql(u8, word, "throw")
        || std.mem.eql(u8, word, "typeof")
        || std.mem.eql(u8, word, "void")
        || std.mem.eql(u8, word, "delete")
        || std.mem.eql(u8, word, "in")
        || std.mem.eql(u8, word, "instanceof")
        || std.mem.eql(u8, word, "new")
        || std.mem.eql(u8, word, "yield")
        || std.mem.eql(u8, word, "await")
        || std.mem.eql(u8, word, "of")
        || std.mem.eql(u8, word, "else")
        || std.mem.eql(u8, word, "do");
}

fn isRegexPrecedingPunctuator(tok: []const u8) -> bool {
    if (tok.len == 0) {
        return true;
    }
    if (std.mem.eql(u8, tok, "++") || std.mem.eql(u8, tok, "--")) {
        return false;
    }
    const last = tok[tok.len - 1];
    if (last == ')' || last == ']' || last == '}') {
        return false;
    }
    return true;
}

fn scanTemplateContinuation(code: []const u8, start: usize) -> Token {
    let i: usize = start + 1;
    while (i < code.len) {
        const c = code[i];
        if (c == '\\' && i + 1 < code.len) {
            i += 2;
            continue;
        }
        if (c == '`') {
            return Token{
                .kind = .TemplateTail,
                .value = code[start .. i + 1],
                .closed = true,
            };
        }
        if (c == '$' && i + 1 < code.len && code[i + 1] == '{') {
            return Token{
                .kind = .TemplateMiddle,
                .value = code[start .. i + 2],
                .closed = true,
            };
        }
        i += 1;
    }
    return Token{
        .kind = .TemplateTail,
        .value = code[start..code.len],
        .closed = false,
    };
}

/// Tokenize JavaScript source code into `Token` slices, including comments, strings,
/// template literals (`TemplateHead`/`TemplateMiddle`/`TemplateTail`/`NoSubstitutionTemplate`),
/// and regular expression literals.
pub fn tokenize(allocator: std.mem.Allocator, code: []const u8) -> ![]Token {
    let tokens: std.ArrayListUnmanaged(Token) = .{};
    errdefer tokens.deinit(allocator);

    let brace_stack: std.ArrayListUnmanaged(u8) = .{};
    defer brace_stack.deinit(allocator);

    let pos: usize = 0;
    let expect_regex: bool = true;

    while (pos < code.len) {
        const b = code[pos];

        // LineTerminatorSequence
        if (b == '\n') {
            try tokens.append(allocator, Token{ .kind = .LineTerminatorSequence, .value = code[pos .. pos + 1] });
            pos += 1;
            continue;
        }
        if (b == '\r') {
            let end = pos + 1;
            if (end < code.len && code[end] == '\n') {
                end += 1;
            }
            try tokens.append(allocator, Token{ .kind = .LineTerminatorSequence, .value = code[pos..end] });
            pos = end;
            continue;
        }

        // WhiteSpace
        if (isSpace(b)) {
            let end = pos + 1;
            while (end < code.len && isSpace(code[end])) {
                end += 1;
            }
            try tokens.append(allocator, Token{ .kind = .WhiteSpace, .value = code[pos..end] });
            pos = end;
            continue;
        }

        // Comments or RegularExpressionLiteral or `/` punctuator
        if (b == '/') {
            if (pos + 1 < code.len && code[pos + 1] == '/') {
                let end = pos + 2;
                while (end < code.len && code[end] != '\n' && code[end] != '\r') {
                    end += 1;
                }
                try tokens.append(allocator, Token{ .kind = .SingleLineComment, .value = code[pos..end] });
                pos = end;
                continue;
            }
            if (pos + 1 < code.len && code[pos + 1] == '*') {
                let end = pos + 2;
                let closed = false;
                while (end + 1 < code.len) {
                    if (code[end] == '*' && code[end + 1] == '/') {
                        end += 2;
                        closed = true;
                        break;
                    }
                    end += 1;
                }
                if (!closed) {
                    end = code.len;
                }
                try tokens.append(allocator, Token{ .kind = .MultiLineComment, .value = code[pos..end], .closed = closed });
                pos = end;
                continue;
            }
            if (expect_regex) {
                let end = pos + 1;
                let in_class = false;
                let closed = false;
                while (end < code.len) {
                    const c = code[end];
                    if (c == '\\' && end + 1 < code.len) {
                        end += 2;
                        continue;
                    }
                    if (c == '[') {
                        in_class = true;
                    } else if (c == ']') {
                        in_class = false;
                    } else if (c == '/' && !in_class) {
                        end += 1;
                        closed = true;
                        break;
                    } else if (c == '\n' || c == '\r') {
                        break;
                    }
                    end += 1;
                }
                if (closed) {
                    while (end < code.len && isIdentPart(code[end])) {
                        end += 1;
                    }
                    try tokens.append(allocator, Token{ .kind = .RegularExpressionLiteral, .value = code[pos..end], .closed = true });
                    pos = end;
                    expect_regex = false;
                    continue;
                }
            }
        }

        // StringLiteral
        if (b == '\'' || b == '"') {
            let end = pos + 1;
            let closed = false;
            while (end < code.len) {
                const c = code[end];
                if (c == '\\' && end + 1 < code.len) {
                    end += 2;
                    continue;
                }
                if (c == b) {
                    end += 1;
                    closed = true;
                    break;
                }
                if (c == '\n' || c == '\r') {
                    break;
                }
                end += 1;
            }
            try tokens.append(allocator, Token{ .kind = .StringLiteral, .value = code[pos..end], .closed = closed });
            pos = end;
            expect_regex = false;
            continue;
        }

        // Template literal start (`...` or `...${)
        if (b == '`') {
            let end = pos + 1;
            let is_head = false;
            let closed = false;
            while (end < code.len) {
                const c = code[end];
                if (c == '\\' && end + 1 < code.len) {
                    end += 2;
                    continue;
                }
                if (c == '`') {
                    end += 1;
                    closed = true;
                    break;
                }
                if (c == '$' && end + 1 < code.len && code[end + 1] == '{') {
                    end += 2;
                    is_head = true;
                    closed = true;
                    break;
                }
                end += 1;
            }
            if (is_head) {
                try brace_stack.append(allocator, 1);
                try tokens.append(allocator, Token{ .kind = .TemplateHead, .value = code[pos..end], .closed = true });
                expect_regex = true;
            } else {
                try tokens.append(allocator, Token{ .kind = .NoSubstitutionTemplate, .value = code[pos..end], .closed = closed });
                expect_regex = false;
            }
            pos = end;
            continue;
        }

        // Closing brace: may continue a template expression (`TemplateMiddle` / `TemplateTail`)
        if (b == '}' && brace_stack.items.len > 0) {
            const top = brace_stack.items[brace_stack.items.len - 1];
            * = brace_stack.pop();
            if (top == 1) {
                const tmpl_tok = scanTemplateContinuation(code, pos);
                if (tmpl_tok.kind == .TemplateMiddle) {
                    try brace_stack.append(allocator, 1);
                    expect_regex = true;
                } else {
                    expect_regex = false;
                }
                try tokens.append(allocator, tmpl_tok);
                pos += tmpl_tok.value.len;
                continue;
            }
            try tokens.append(allocator, Token{ .kind = .Punctuator, .value = code[pos .. pos + 1] });
            pos += 1;
            expect_regex = false;
            continue;
        }

        if (b == '{') {
            try brace_stack.append(allocator, 0);
            try tokens.append(allocator, Token{ .kind = .Punctuator, .value = code[pos .. pos + 1] });
            pos += 1;
            expect_regex = true;
            continue;
        }

        // NumericLiteral
        if (isDigit(b) || (b == '.' && pos + 1 < code.len && isDigit(code[pos + 1]))) {
            let end = pos;
            if (b == '0' && pos + 1 < code.len && (code[pos + 1] == 'x' || code[pos + 1] == 'X')) {
                end = pos + 2;
                while (end < code.len && (isHexDigit(code[end]) || code[end] == '_')) {
                    end += 1;
                }
            } else {
                while (end < code.len && (isDigit(code[end]) || code[end] == '_')) {
                    end += 1;
                }
                if (end < code.len && code[end] == '.') {
                    end += 1;
                    while (end < code.len && (isDigit(code[end]) || code[end] == '_')) {
                        end += 1;
                    }
                }
                if (end < code.len && (code[end] == 'e' || code[end] == 'E')) {
                    end += 1;
                    if (end < code.len && (code[end] == '+' || code[end] == '-')) {
                        end += 1;
                    }
                    while (end < code.len && (isDigit(code[end]) || code[end] == '_')) {
                        end += 1;
                    }
                }
            }
            if (end < code.len && code[end] == 'n') {
                end += 1;
            }
            try tokens.append(allocator, Token{ .kind = .NumericLiteral, .value = code[pos..end] });
            pos = end;
            expect_regex = false;
            continue;
        }

        // IdentifierName
        if (isIdentStart(b)) {
            let end = pos + 1;
            while (end < code.len && isIdentPart(code[end])) {
                end += 1;
            }
            const word = code[pos..end];
            try tokens.append(allocator, Token{ .kind = .IdentifierName, .value = word });
            pos = end;
            expect_regex = isRegexPrecedingKeyword(word);
            continue;
        }

        // Punctuator (2-char check for ++ / --)
        let end = pos + 1;
        if ((b == '+' && pos + 1 < code.len && code[pos + 1] == '+')
            || (b == '-' && pos + 1 < code.len && code[pos + 1] == '-')) {
            end = pos + 2;
        }
        const punct = code[pos..end];
        try tokens.append(allocator, Token{ .kind = .Punctuator, .value = punct });
        pos = end;
        expect_regex = isRegexPrecedingPunctuator(punct);
    }

    return try tokens.toOwnedSlice(allocator);
}

fn appendFilledPreservingNewlines(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), body: []const u8, fillChar: u8) -> !void {
    let i: usize = 0;
    while (i < body.len) {
        if (body[i] == '\n') {
            try out.append(allocator, '\n');
        } else {
            try out.append(allocator, fillChar);
        }
        i += 1;
    }
}

fn shouldStrip(body: []const u8, filter: FilterFn?) -> bool {
    if (f := filter) {
        return f(body);
    }
    return true;
}

/// Strip a single JavaScript token according to `strip-literal@4.0.0` rules,
/// preserving exact byte length and newline positions.
pub fn stripLiteralFromToken(allocator: std.mem.Allocator, token: Token, fillChar: u8, filter: FilterFn?) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    if (token.kind == .SingleLineComment) {
        try out.appendNTimes(allocator, FILL_COMMENT, token.value.len);
        return try out.toOwnedSlice(allocator);
    }
    if (token.kind == .MultiLineComment) {
        try appendFilledPreservingNewlines(allocator, &out, token.value, FILL_COMMENT);
        return try out.toOwnedSlice(allocator);
    }
    if (token.kind == .StringLiteral) {
        if (!token.closed || token.value.len < 2) {
            return try allocator.dupe(u8, token.value);
        }
        const body = token.value[1 .. token.value.len - 1];
        if (shouldStrip(body, filter)) {
            try out.append(allocator, token.value[0]);
            try out.appendNTimes(allocator, fillChar, body.len);
            try out.append(allocator, token.value[token.value.len - 1]);
            return try out.toOwnedSlice(allocator);
        }
        return try allocator.dupe(u8, token.value);
    }
    if (token.kind == .NoSubstitutionTemplate) {
        if (!token.closed || token.value.len < 2) {
            return try allocator.dupe(u8, token.value);
        }
        const body = token.value[1 .. token.value.len - 1];
        if (shouldStrip(body, filter)) {
            try out.append(allocator, '`');
            try appendFilledPreservingNewlines(allocator, &out, body, fillChar);
            try out.append(allocator, '`');
            return try out.toOwnedSlice(allocator);
        }
        return try allocator.dupe(u8, token.value);
    }
    if (token.kind == .RegularExpressionLiteral) {
        const body = token.value;
        if (shouldStrip(body, filter) && body.len >= 2 && body[0] == '/') {
            let last_slash: usize = body.len - 1;
            while (last_slash > 0 && body[last_slash] != '/') {
                last_slash -= 1;
            }
            if (last_slash > 0) {
                try out.append(allocator, '/');
                try out.appendNTimes(allocator, fillChar, last_slash - 1);
                try out.append(allocator, '/');
                try out.appendSlice(allocator, body[last_slash + 1 ..]);
                return try out.toOwnedSlice(allocator);
            }
        }
        return try allocator.dupe(u8, token.value);
    }
    if (token.kind == .TemplateHead) {
        if (token.value.len >= 3) {
            const body = token.value[1 .. token.value.len - 2];
            if (shouldStrip(body, filter)) {
                try out.append(allocator, '`');
                try appendFilledPreservingNewlines(allocator, &out, body, fillChar);
                try out.appendSlice(allocator, "${");
                return try out.toOwnedSlice(allocator);
            }
        }
        return try allocator.dupe(u8, token.value);
    }
    if (token.kind == .TemplateTail) {
        if (token.closed && token.value.len >= 2) {
            const body = token.value[1 .. token.value.len - 1];
            if (shouldStrip(body, filter)) {
                try out.append(allocator, '}');
                try appendFilledPreservingNewlines(allocator, &out, body, fillChar);
                try out.append(allocator, '`');
                return try out.toOwnedSlice(allocator);
            }
        }
        return try allocator.dupe(u8, token.value);
    }
    if (token.kind == .TemplateMiddle) {
        if (token.value.len >= 3) {
            const body = token.value[1 .. token.value.len - 2];
            if (shouldStrip(body, filter)) {
                try out.append(allocator, '}');
                try appendFilledPreservingNewlines(allocator, &out, body, fillChar);
                try out.appendSlice(allocator, "${");
                return try out.toOwnedSlice(allocator);
            }
        }
        return try allocator.dupe(u8, token.value);
    }
    return try allocator.dupe(u8, token.value);
}

/// Strip comments, string literals, template literals, and regular expression literals from JS code.
/// Mirrors `stripLiteral(code, options)` from npm `strip-literal@4.0.0`.
pub fn stripLiteral(allocator: std.mem.Allocator, code: []const u8, options: StripLiteralOptions) -> ![]u8 {
    const detailed = try stripLiteralDetailed(allocator, code, options);
    allocator.free(detailed.tokens);
    return detailed.result;
}

/// Strip literals from JS code and return both the stripped output and the parsed token list.
/// Mirrors `stripLiteralDetailed(code, options)` from npm `strip-literal@4.0.0`.
pub fn stripLiteralDetailed(allocator: std.mem.Allocator, code: []const u8, options: StripLiteralOptions) -> !StripLiteralDetailedResult {
    const tokens = try tokenize(allocator, code);
    errdefer allocator.free(tokens);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < tokens.len) {
        const piece = try stripLiteralFromToken(allocator, tokens[i], options.fillChar, options.filter);
        defer allocator.free(piece);
        try out.appendSlice(allocator, piece);
        i += 1;
    }

    return StripLiteralDetailedResult{
        .result = try out.toOwnedSlice(allocator),
        .tokens = tokens,
    };
}

/// Alias for `stripLiteralDetailed` matching the upstream `stripLiteralJsTokens` export.
pub fn stripLiteralJsTokens(allocator: std.mem.Allocator, code: []const u8, options: StripLiteralOptions) -> !StripLiteralDetailedResult {
    return stripLiteralDetailed(allocator, code, options);
}
