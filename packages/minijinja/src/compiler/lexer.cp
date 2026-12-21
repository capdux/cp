// Full Jinja2/MiniJinja lexer supporting custom delimiters, whitespace control
// (`{{-`, `-}}`, `{%+`, `+%}`, `trim_blocks`, `lstrip_blocks`, `keep_trailing_newline`),
// `raw`/`endraw` blocks, comments, line statements, line comments, strings, numbers, and operators.
// Ported from `minijinja@3.1.0/src/compiler/lexer.rs`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { isSpace, isDigit, isHexDigit } from "cap:ascii";
import { MjError, ErrorKind, Span, Result } from "../error.cp";
import {
    SyntaxConfig,
    WhitespaceConfig,
    Whitespace,
    DelimiterKind,
    startsWithAt,
    stripTrailingNewline,
    trimEndWhitespace,
    trimStartWhitespace,
    lstripBlockLine,
    trimSingleLeadingNewline,
} from "../syntax.cp";
import {
    unescapeString,
    parseIntLiteral,
    parseFloatLiteral,
    isIdentStart,
    isIdentContinue,
} from "../utils.cp";
import { SourceLoc } from "../debug.cp";
import { Token, TokenKind, TokenStream } from "./tokens.cp";

/// Current scanning state of the MiniJinja lexer.
pub enum LexerMode {
    /// Scanning raw template text outside tags.
    Template,
    /// Scanning tokens inside `{{ ... }}`.
    Variable,
    /// Scanning tokens inside `{% ... %}`.
    Block,
    /// Scanning tokens inside a line statement (`# ... \n`).
    LineStatement,
}

/// Stateful MiniJinja tokenizer.
/// Mirrors `minijinja::compiler::lexer::Tokenizer`.
pub struct Lexer {
    source: []const u8,
    pos: usize = 0,
    loc: SourceLoc = SourceLoc.start(),
    mode: LexerMode = LexerMode.Template,
    syntax: SyntaxConfig = SyntaxConfig.default(),
    ws_config: WhitespaceConfig = WhitespaceConfig.default(),
    /// Whether the next template data chunk should have leading whitespace trimmed (`-}}` / `-%}`).
    trim_leading_ws: bool = false,
    /// Whether the next template data chunk should have a single leading newline trimmed (`trim_blocks`).
    trim_single_nl: bool = false,
    /// Whether we are currently at the start of a line in template mode.
    at_line_start: bool = true,
    /// Nesting depth of `()`, `[]`, `{}` inside line statements so newlines inside parens don't terminate them.
    paren_balance: usize = 0,

    /// Initializes a lexer for full template tokenization.
    pub static fn init(
        raw_source: []const u8,
        syntax_cfg: SyntaxConfig,
        ws_cfg: WhitespaceConfig,
    ): Lexer {
        const trimmed = stripTrailingNewline(raw_source, ws_cfg.keep_trailing_newline);
        return Lexer{
            source: trimmed,
            pos: 0,
            loc: SourceLoc.start(),
            mode: LexerMode.Template,
            syntax: syntax_cfg,
            ws_config: ws_cfg,
            trim_leading_ws: false,
            trim_single_nl: false,
            at_line_start: true,
            paren_balance: 0,
        };
    }

    /// Initializes a lexer starting directly in expression mode (for `compile_expression`).
    pub static fn initExpr(raw_source: []const u8): Lexer {
        return Lexer{
            source: raw_source,
            pos: 0,
            loc: SourceLoc.start(),
            mode: LexerMode.Variable,
            syntax: SyntaxConfig.default(),
            ws_config: WhitespaceConfig.default(),
            trim_leading_ws: false,
            trim_single_nl: false,
            at_line_start: false,
            paren_balance: 0,
        };
    }

    /// Advances `pos` and `loc` by `n` bytes.
    fn advance(*_, n: usize) {
        const clamped = if (_.pos + n > _.source.len) _.source.len - _.pos else n;
        _.loc.advanceSlice(_.source[_.pos .. _.pos + clamped]);
        _.pos += clamped;
    }

    /// Tokenizes the entire template into a `TokenStream`.
    pub fn tokenizeAll(*_, alloc: std.mem.Allocator): Result(TokenStream) {
        let stream = TokenStream.init();
        while (_.pos < _.source.len) {
            const step_err = switch (_.mode) {
                .Template => _.lexTemplateData(alloc, *stream),
                .Variable, .Block, .LineStatement => _.lexCodeToken(alloc, *stream),
            };
            if (e := step_err) {
                stream.deinit(alloc);
                return Result(TokenStream){ .Err = e };
            }
        }
        // Check for unclosed variable or block tags
        if (_.mode == LexerMode.Variable) {
            stream.deinit(alloc);
            return Result(TokenStream){
                .Err = MjError.syntaxError("unexpected end of template, expected variable end", _.loc.spanTo(_.loc)),
            };
        }
        if (_.mode == LexerMode.Block) {
            stream.deinit(alloc);
            return Result(TokenStream){
                .Err = MjError.syntaxError("unexpected end of template, expected block end", _.loc.spanTo(_.loc)),
            };
        }
        if (_.mode == LexerMode.LineStatement) {
            stream.push(alloc, Token.simple(TokenKind.BlockEnd, _.loc.spanTo(_.loc))) catch {
                stream.deinit(alloc);
                return Result(TokenStream){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
        }
        stream.push(alloc, Token.simple(TokenKind.Eof, _.loc.spanTo(_.loc))) catch {
            stream.deinit(alloc);
            return Result(TokenStream){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(TokenStream){ .Ok = stream };
    }

    /// Tokenizes a standalone expression (no `{{ }}` delimiters expected).
    pub fn tokenizeExpr(*_, alloc: std.mem.Allocator): Result(TokenStream) {
        let stream = TokenStream.init();
        while (_.pos < _.source.len) {
            _.skipCodeWhitespace();
            if (_.pos >= _.source.len) break;
            const step_err = _.lexSingleCodeAtom(alloc, *stream);
            if (e := step_err) {
                stream.deinit(alloc);
                return Result(TokenStream){ .Err = e };
            }
        }
        stream.push(alloc, Token.simple(TokenKind.Eof, _.loc.spanTo(_.loc))) catch {
            stream.deinit(alloc);
            return Result(TokenStream){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(TokenStream){ .Ok = stream };
    }

    /// Scans raw template data up to the next delimiter, handling comments, `raw`, and whitespace trim.
    fn lexTemplateData(*_, alloc: std.mem.Allocator, stream: *TokenStream): MjError? {
        const start_pos = _.pos;
        const start_loc = _.loc;

        const match_opt = _.syntax.findNextStart(_.source, _.pos, _.at_line_start);
        if (match_opt == null) {
            // Remaining input is all template data
            const raw_data = _.source[start_pos..];
            _.advance(raw_data.len);
            const data = _.applyLeadingTrim(raw_data);
            if (data.len > 0) {
                stream.push(alloc, Token.templateData(data, start_loc.spanTo(_.loc))) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
            }
            return null;
        }

        const m = match_opt.?;
        const raw_slice = _.source[start_pos..m.offset];
        _.advance(m.offset - start_pos);
        const delim_loc = _.loc;

        // Apply pending leading whitespace trim from previous closing tag
        const lead_trimmed = _.applyLeadingTrim(raw_slice);

        // Inspect optional whitespace control byte (`-` or `+`) immediately after opening delimiter
        let open_ws = Whitespace.Default;
        const after_delim = m.offset + m.len;
        if (m.kind == DelimiterKind.BlockStart ||
            m.kind == DelimiterKind.VariableStart ||
            m.kind == DelimiterKind.CommentStart)
        {
            if (after_delim < _.source.len) {
                if (w := Whitespace.fromByte(_.source[after_delim])) {
                    open_ws = w;
                }
            }
        }

        // Apply trailing whitespace trimming to `lead_trimmed` before this tag
        const text_slice: []const u8 = if (open_ws == Whitespace.Remove)
            trimEndWhitespace(lead_trimmed)
        else if (open_ws == Whitespace.Default &&
            (m.kind == DelimiterKind.BlockStart || m.kind == DelimiterKind.CommentStart) &&
            _.ws_config.lstrip_blocks)
            lstripBlockLine(lead_trimmed)
        else if (m.kind == DelimiterKind.LineStatement || m.kind == DelimiterKind.LineComment)
            lstripBlockLine(lead_trimmed)
        else
            lead_trimmed;

        if (text_slice.len > 0) {
            stream.push(alloc, Token.templateData(text_slice, start_loc.spanTo(delim_loc))) catch {
                return MjError.new(ErrorKind.InternalError, "out of memory");
            };
        }

        // Advance past opening delimiter (+ optional `-` / `+` byte)
        _.advance(m.len);
        if (open_ws != Whitespace.Default) {
            _.advance(1);
        }

        switch (m.kind) {
            .VariableStart => {
                _.mode = LexerMode.Variable;
                _.at_line_start = false;
                stream.push(alloc, Token.simple(TokenKind.VariableStart, delim_loc.spanTo(_.loc))) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            },
            .BlockStart => {
                // Check for `{% raw %}` block
                if (raw_err := _.tryConsumeRawBlock(alloc, stream)) {
                    return raw_err;
                }
                if (_.mode == LexerMode.Template) {
                    // `raw` block was consumed completely
                    return null;
                }
                _.mode = LexerMode.Block;
                _.at_line_start = false;
                stream.push(alloc, Token.simple(TokenKind.BlockStart, delim_loc.spanTo(_.loc))) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            },
            .CommentStart => {
                return _.consumeBlockComment(delim_loc);
            },
            .LineStatement => {
                _.mode = LexerMode.LineStatement;
                _.paren_balance = 0;
                _.at_line_start = false;
                stream.push(alloc, Token.simple(TokenKind.BlockStart, delim_loc.spanTo(_.loc))) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            },
            .LineComment => {
                while (_.pos < _.source.len && _.source[_.pos] != '\n') {
                    _.advance(1);
                }
                if (_.pos < _.source.len && _.source[_.pos] == '\n') {
                    _.advance(1);
                    _.at_line_start = true;
                }
                return null;
            },
        }
    }

    fn applyLeadingTrim(*_, data: []const u8): []const u8 {
        if (_.trim_leading_ws) {
            _.trim_leading_ws = false;
            _.trim_single_nl = false;
            return trimStartWhitespace(data);
        }
        if (_.trim_single_nl) {
            _.trim_single_nl = false;
            return trimSingleLeadingNewline(data);
        }
        return data;
    }

    /// Consumes a `{# ... #}` comment until matching `comment_end`.
    fn consumeBlockComment(*_, start_loc: SourceLoc): MjError? {
        const cend = _.syntax.comment_end;
        while (_.pos < _.source.len) {
            // Check for `-` or `+` right before comment_end
            if (_.pos + 1 + cend.len <= _.source.len &&
                (_.source[_.pos] == '-' || _.source[_.pos] == '+') &&
                startsWithAt(_.source, _.pos + 1, cend))
            {
                const ws_b = _.source[_.pos];
                _.advance(1 + cend.len);
                if (ws_b == '-') {
                    _.trim_leading_ws = true;
                } else {
                    _.trim_leading_ws = false;
                    _.trim_single_nl = false;
                }
                _.mode = LexerMode.Template;
                _.at_line_start = false;
                return null;
            }
            if (startsWithAt(_.source, _.pos, cend)) {
                _.advance(cend.len);
                if (_.ws_config.trim_blocks) {
                    _.trim_single_nl = true;
                }
                _.mode = LexerMode.Template;
                _.at_line_start = false;
                return null;
            }
            _.advance(1);
        }
        return MjError.syntaxError("unclosed comment", start_loc.spanTo(_.loc));
    }

    /// Checks if the current block tag is `{% raw %}` and if so consumes everything up to `{% endraw %}`.
    /// Sets `_.mode = LexerMode.Block` if it is NOT a raw block, or keeps `LexerMode.Template` if handled.
    fn tryConsumeRawBlock(*_, alloc: std.mem.Allocator, stream: *TokenStream): MjError? {
        let probe = _.pos;
        while (probe < _.source.len && isSpace(_.source[probe])) : (probe += 1) {}
        if (!startsWithAt(_.source, probe, "raw")) {
            _.mode = LexerMode.Block;
            return null;
        }
        probe += 3;
        if (probe < _.source.len && isIdentContinue(_.source[probe])) {
            _.mode = LexerMode.Block;
            return null;
        }
        while (probe < _.source.len && isSpace(_.source[probe])) : (probe += 1) {}
        let raw_close_trim = false;
        if (probe < _.source.len && (_.source[probe] == '-' || _.source[probe] == '+')) {
            raw_close_trim = _.source[probe] == '-';
            probe += 1;
        }
        if (!startsWithAt(_.source, probe, _.syntax.block_end)) {
            _.mode = LexerMode.Block;
            return null;
        }
        // Confirmed `{% raw %}`! Advance past `raw %}`
        _.advance((probe + _.syntax.block_end.len) - _.pos);
        const raw_start_pos = _.pos;
        const raw_start_loc = _.loc;

        // Scan forward for `{% endraw %}`
        while (_.pos < _.source.len) {
            if (startsWithAt(_.source, _.pos, _.syntax.block_start)) {
                const candidate_end_pos = _.pos;
                const candidate_end_loc = _.loc;
                let p = _.pos + _.syntax.block_start.len;
                let endraw_open_trim = false;
                if (p < _.source.len && (_.source[p] == '-' || _.source[p] == '+')) {
                    endraw_open_trim = _.source[p] == '-';
                    p += 1;
                }
                while (p < _.source.len && isSpace(_.source[p])) : (p += 1) {}
                if (startsWithAt(_.source, p, "endraw")) {
                    p += 6;
                    if (p >= _.source.len || !isIdentContinue(_.source[p])) {
                        while (p < _.source.len && isSpace(_.source[p])) : (p += 1) {}
                        let endraw_close_trim = false;
                        if (p < _.source.len && (_.source[p] == '-' || _.source[p] == '+')) {
                            endraw_close_trim = _.source[p] == '-';
                            p += 1;
                        }
                        if (startsWithAt(_.source, p, _.syntax.block_end)) {
                            const raw_body = _.source[raw_start_pos..candidate_end_pos];
                            const s_trimmed = if (raw_close_trim) trimStartWhitespace(raw_body) else raw_body;
                            const body = if (endraw_open_trim) trimEndWhitespace(s_trimmed) else s_trimmed;
                            if (body.len > 0) {
                                stream.push(alloc, Token.templateData(body, raw_start_loc.spanTo(candidate_end_loc))) catch {
                                    return MjError.new(ErrorKind.InternalError, "out of memory");
                                };
                            }
                            _.advance((p + _.syntax.block_end.len) - _.pos);
                            _.trim_leading_ws = endraw_close_trim;
                            _.trim_single_nl = !endraw_close_trim && _.ws_config.trim_blocks;
                            _.mode = LexerMode.Template;
                            return null;
                        }
                    }
                }
            }
            _.advance(1);
        }
        return MjError.syntaxError("unclosed {% raw %} block", raw_start_loc.spanTo(_.loc));
    }

    fn skipCodeWhitespace(*_) {
        while (_.pos < _.source.len) {
            const b = _.source[_.pos];
            if (_.mode == LexerMode.LineStatement && b == '\n' && _.paren_balance == 0) {
                break;
            }
            if (!isSpace(b)) break;
            _.advance(1);
        }
    }

    /// Scans one token inside `{{ ... }}`, `{% ... %}`, or a line statement.
    fn lexCodeToken(*_, alloc: std.mem.Allocator, stream: *TokenStream): MjError? {
        _.skipCodeWhitespace();
        if (_.pos >= _.source.len) return null;

        // Check for closing delimiter
        if (_.mode == LexerMode.Variable) {
            const vend = _.syntax.variable_end;
            if (_.pos + 1 + vend.len <= _.source.len &&
                (_.source[_.pos] == '-' || _.source[_.pos] == '+') &&
                startsWithAt(_.source, _.pos + 1, vend))
            {
                const start_loc = _.loc;
                const ws_b = _.source[_.pos];
                _.advance(1 + vend.len);
                _.trim_leading_ws = ws_b == '-';
                _.trim_single_nl = false;
                _.mode = LexerMode.Template;
                _.at_line_start = false;
                stream.push(alloc, Token.simple(TokenKind.VariableEnd, start_loc.spanTo(_.loc))) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            }
            if (startsWithAt(_.source, _.pos, vend)) {
                const start_loc = _.loc;
                _.advance(vend.len);
                _.trim_leading_ws = false;
                _.trim_single_nl = false;
                _.mode = LexerMode.Template;
                _.at_line_start = false;
                stream.push(alloc, Token.simple(TokenKind.VariableEnd, start_loc.spanTo(_.loc))) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            }
        } else if (_.mode == LexerMode.Block) {
            const bend = _.syntax.block_end;
            if (_.pos + 1 + bend.len <= _.source.len &&
                (_.source[_.pos] == '-' || _.source[_.pos] == '+') &&
                startsWithAt(_.source, _.pos + 1, bend))
            {
                const start_loc = _.loc;
                const ws_b = _.source[_.pos];
                _.advance(1 + bend.len);
                _.trim_leading_ws = ws_b == '-';
                _.trim_single_nl = false;
                _.mode = LexerMode.Template;
                _.at_line_start = false;
                stream.push(alloc, Token.simple(TokenKind.BlockEnd, start_loc.spanTo(_.loc))) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            }
            if (startsWithAt(_.source, _.pos, bend)) {
                const start_loc = _.loc;
                _.advance(bend.len);
                _.trim_leading_ws = false;
                _.trim_single_nl = _.ws_config.trim_blocks;
                _.mode = LexerMode.Template;
                _.at_line_start = false;
                stream.push(alloc, Token.simple(TokenKind.BlockEnd, start_loc.spanTo(_.loc))) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            }
        } else if (_.mode == LexerMode.LineStatement) {
            if (_.source[_.pos] == '\n' && _.paren_balance == 0) {
                const start_loc = _.loc;
                _.advance(1);
                _.mode = LexerMode.Template;
                _.at_line_start = true;
                stream.push(alloc, Token.simple(TokenKind.BlockEnd, start_loc.spanTo(_.loc))) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            }
        }

        return _.lexSingleCodeAtom(alloc, stream);
    }

    /// Lexes a single expression/statement atom (string, number, ident, operator, punctuation).
    fn lexSingleCodeAtom(*_, alloc: std.mem.Allocator, stream: *TokenStream): MjError? {
        const start_loc = _.loc;
        const b = _.source[_.pos];

        // String literal
        if (b == '\'' || b == '"') {
            return _.lexString(alloc, stream, b);
        }

        // Number literal
        if (isDigit(b)) {
            return _.lexNumber(alloc, stream);
        }

        // Identifier
        if (isIdentStart(b)) {
            const start_pos = _.pos;
            while (_.pos < _.source.len && isIdentContinue(_.source[_.pos])) {
                _.advance(1);
            }
            const name = _.source[start_pos.._.pos];
            stream.push(alloc, Token.ident(name, start_loc.spanTo(_.loc))) catch {
                return MjError.new(ErrorKind.InternalError, "out of memory");
            };
            return null;
        }

        // Two-character operators
        if (_.pos + 1 < _.source.len) {
            const b2 = _.source[_.pos + 1];
            const two_kind: TokenKind? = if (b == '=' && b2 == '=') TokenKind.Eq
                else if (b == '!' && b2 == '=') TokenKind.Ne
                else if (b == '<' && b2 == '=') TokenKind.Le
                else if (b == '>' && b2 == '=') TokenKind.Ge
                else if (b == '/' && b2 == '/') TokenKind.FloorDiv
                else if (b == '*' && b2 == '*') TokenKind.Pow
                else null;
            if (tk := two_kind) {
                _.advance(2);
                stream.push(alloc, Token.simple(tk, start_loc.spanTo(_.loc))) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            }
        }

        // Single-character operators and punctuation
        const one_kind: TokenKind? = switch (b) {
            '+' => TokenKind.Plus,
            '-' => TokenKind.Minus,
            '*' => TokenKind.Mul,
            '/' => TokenKind.Div,
            '%' => TokenKind.Mod,
            '~' => TokenKind.Tilde,
            '<' => TokenKind.Lt,
            '>' => TokenKind.Gt,
            '=' => TokenKind.Assign,
            '.' => TokenKind.Dot,
            ',' => TokenKind.Comma,
            ':' => TokenKind.Colon,
            '|' => TokenKind.Pipe,
            '(' => TokenKind.ParenOpen,
            ')' => TokenKind.ParenClose,
            '[' => TokenKind.BracketOpen,
            ']' => TokenKind.BracketClose,
            '{' => TokenKind.BraceOpen,
            '}' => TokenKind.BraceClose,
            else => null,
        };
        if (tk := one_kind) {
            if (tk == TokenKind.ParenOpen || tk == TokenKind.BracketOpen || tk == TokenKind.BraceOpen) {
                _.paren_balance += 1;
            } else if ((tk == TokenKind.ParenClose || tk == TokenKind.BracketClose || tk == TokenKind.BraceClose) && _.paren_balance > 0) {
                _.paren_balance -= 1;
            }
            _.advance(1);
            stream.push(alloc, Token.simple(tk, start_loc.spanTo(_.loc))) catch {
                return MjError.new(ErrorKind.InternalError, "out of memory");
            };
            return null;
        }

        _.advance(1);
        return MjError.syntaxError("unexpected character in template", start_loc.spanTo(_.loc));
    }

    fn lexString(*_, alloc: std.mem.Allocator, stream: *TokenStream, quote: u8): MjError? {
        const start_loc = _.loc;
        _.advance(1); // skip opening quote
        const content_start = _.pos;
        let has_escape = false;
        while (_.pos < _.source.len) {
            const c = _.source[_.pos];
            if (c == '\\') {
                has_escape = true;
                _.advance(1);
                if (_.pos < _.source.len) _.advance(1);
                continue;
            }
            if (c == quote) {
                const raw = _.source[content_start.._.pos];
                _.advance(1);
                const sp = start_loc.spanTo(_.loc);
                if (!has_escape) {
                    stream.push(alloc, Token.strBorrowed(raw, sp)) catch {
                        return MjError.new(ErrorKind.InternalError, "out of memory");
                    };
                    return null;
                }
                const unesc = unescapeString(alloc, raw);
                if (unesc.isErr()) {
                    let e = unesc.unwrapErr();
                    e.span_val = sp;
                    e.lineno = usize(sp.start_line);
                    return e;
                }
                stream.push(alloc, Token.strOwned(unesc.unwrap(), sp)) catch {
                    unsafe { alloc.free(unesc.unwrap()); }
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            }
            _.advance(1);
        }
        return MjError.syntaxError("unterminated string literal", start_loc.spanTo(_.loc));
    }

    fn lexNumber(*_, alloc: std.mem.Allocator, stream: *TokenStream): MjError? {
        const start_loc = _.loc;
        const start_pos = _.pos;
        let is_float = false;

        // Check radix prefix 0x / 0o / 0b
        if (_.source[_.pos] == '0' && _.pos + 1 < _.source.len) {
            const p = _.source[_.pos + 1];
            if (p == 'x' || p == 'X' || p == 'o' || p == 'O' || p == 'b' || p == 'B') {
                _.advance(2);
                while (_.pos < _.source.len && (isHexDigit(_.source[_.pos]) || _.source[_.pos] == '_')) {
                    _.advance(1);
                }
                const raw = _.source[start_pos.._.pos];
                const sp = start_loc.spanTo(_.loc);
                const val_opt = parseIntLiteral(raw);
                if (val_opt == null) {
                    return MjError.syntaxError("invalid integer literal", sp);
                }
                stream.push(alloc, Token.intTok(val_opt.?, sp)) catch {
                    return MjError.new(ErrorKind.InternalError, "out of memory");
                };
                return null;
            }
        }

        while (_.pos < _.source.len && (isDigit(_.source[_.pos]) || _.source[_.pos] == '_')) {
            _.advance(1);
        }

        // Fractional part `.digits` (only if followed by digit, not `.attr`)
        if (_.pos + 1 < _.source.len && _.source[_.pos] == '.' && isDigit(_.source[_.pos + 1])) {
            is_float = true;
            _.advance(1);
            while (_.pos < _.source.len && (isDigit(_.source[_.pos]) || _.source[_.pos] == '_')) {
                _.advance(1);
            }
        }

        // Scientific notation exponent `e[+-]?digits`
        if (_.pos < _.source.len && (_.source[_.pos] == 'e' || _.source[_.pos] == 'E')) {
            let probe = _.pos + 1;
            if (probe < _.source.len && (_.source[probe] == '+' || _.source[probe] == '-')) {
                probe += 1;
            }
            if (probe < _.source.len && isDigit(_.source[probe])) {
                is_float = true;
                _.advance(probe - _.pos);
                while (_.pos < _.source.len && (isDigit(_.source[_.pos]) || _.source[_.pos] == '_')) {
                    _.advance(1);
                }
            }
        }

        const raw = _.source[start_pos.._.pos];
        const sp = start_loc.spanTo(_.loc);
        if (is_float) {
            const fv_opt = parseFloatLiteral(raw);
            if (fv_opt == null) {
                return MjError.syntaxError("invalid float literal", sp);
            }
            stream.push(alloc, Token.floatTok(fv_opt.?, sp)) catch {
                return MjError.new(ErrorKind.InternalError, "out of memory");
            };
            return null;
        }
        const iv_opt = parseIntLiteral(raw);
        if (iv_opt == null) {
            return MjError.syntaxError("invalid integer literal", sp);
        }
        stream.push(alloc, Token.intTok(iv_opt.?, sp)) catch {
            return MjError.new(ErrorKind.InternalError, "out of memory");
        };
        return null;
    }
}

/// Convenience function to tokenize a full template string.
pub fn tokenize(
    alloc: std.mem.Allocator,
    source: []const u8,
    syntax: SyntaxConfig,
    ws_config: WhitespaceConfig,
): Result(TokenStream) {
    let lexer = Lexer.init(source, syntax, ws_config);
    return lexer.tokenizeAll(alloc);
}

/// Convenience function to tokenize a standalone Jinja2 expression.
pub fn tokenizeExpression(alloc: std.mem.Allocator, source: []const u8): Result(TokenStream) {
    let lexer = Lexer.initExpr(source);
    return lexer.tokenizeExpr(alloc);
}
