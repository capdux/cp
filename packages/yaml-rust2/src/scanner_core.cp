// Low-level YAML 1.2 character stream cursor, directive, anchor, tag, and scalar scanner.
// Ported 1:1 from `yaml-rust2@0.13.2/src/scanner.rs` (character cursor & scan_* methods).

import {
    UNICODE_NEL,
    UNICODE_NBSP,
    UNICODE_LS,
    UNICODE_PS,
    isZ,
    isBreak,
    isBreakz,
    isBlank,
    isBlankOrBreakz,
    isDigit,
    isAlpha,
    isHex,
    asHex,
    isFlow,
    isBom,
    isYamlNonBreak,
    isYamlNonSpace,
    isAnchorChar,
    isWordChar,
    isUriChar,
    isTagChar,
    decodeUtf8At,
    bytesEq,
} from "./char_traits.cp";

import {
    TScalarStyle,
    Chomping,
    Marker,
    ScanError,
    TokenTypeKind,
    Token,
    StringSpan,
    StringArena,
} from "./scanner_types.cp";

/// Result of scanning a single token in `ScannerCore`.
pub struct ScanTokenResult {
    pub ok: bool,
    pub token: Token,
    pub err: ScanError,

    pub static fn success(tok: Token): ScanTokenResult {
        return ScanTokenResult {
            ok: true,
            token: tok,
            err: ScanError.none(),
        };
    }

    pub static fn failure(e: ScanError): ScanTokenResult {
        return ScanTokenResult {
            ok: false,
            token: Token.simple(Marker.start(), TokenTypeKind.None),
            err: e,
        };
    }
}

/// Result of scanning a version number (`%YAML major.minor`).
pub struct ScanNumberResult {
    pub ok: bool,
    pub value: u32,
    pub err: ScanError,
}

/// Result of scanning a string span (tag handle, URI, directive name).
pub struct ScanSpanResult {
    pub ok: bool,
    pub span: StringSpan,
    pub err: ScanError,
}

/// Result of scanning block scalar line breaks.
pub struct BlockBreaksResult {
    pub ok: bool,
    pub indent: i64,
    pub trailing_breaks_start: usize,
    pub trailing_breaks_len: usize,
    pub err: ScanError,
}

/// Character cursor and scalar/directive scanner state (`ScannerCore`).
pub struct ScannerCore {
    pub src: []const u8,
    pub pos: usize,
    pub mark: Marker,
    pub arena: StringArena,
    pub leading_whitespace: bool,

    /// Initializes a `ScannerCore` over a UTF-8 byte slice.
    pub static fn new(src: []const u8): ScannerCore {
        return ScannerCore {
            src: src,
            pos: 0,
            mark: Marker.start(),
            arena: StringArena.new(),
            leading_whitespace: true,
        };
    }

    /// Returns a slice view of a scanned `StringSpan` from this core's arena.
    pub fn getText(span: StringSpan): []const u8 {
        return _.arena.getSpan(span);
    }

    /// Returns `true` if the cursor has reached the end of input.
    pub fn isEof(): bool {
        return _.pos >= _.src.len;
    }

    /// Peeks the current Unicode scalar value (`0` at EOF).
    pub fn peek0(): u32 {
        if (_.pos >= _.src.len) {
            return 0;
        }
        return decodeUtf8At(_.src, _.pos).codepoint;
    }

    /// Peeks the `n`-th upcoming Unicode scalar value (`0` at EOF).
    pub fn peekAt(n: usize): u32 {
        let p = _.pos;
        let i: usize = 0;
        while (i < n) {
            if (p >= _.src.len) {
                return 0;
            }
            const d = decodeUtf8At(_.src, p);
            if (d.width == 0) {
                return 0;
            }
            p += d.width;
            i += 1;
        }
        if (p >= _.src.len) {
            return 0;
        }
        return decodeUtf8At(_.src, p).codepoint;
    }

    /// Returns `true` if the next `len` ASCII bytes match `lit`.
    pub fn startsWithAscii(lit: string): bool {
        if (_.pos + lit.len > _.src.len) {
            return false;
        }
        let i: usize = 0;
        while (i < lit.len) {
            if (_.src[_.pos + i] != lit[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Advances the cursor by one Unicode character, updating `mark` (`index`, `line`, `col`).
    pub fn skipChar(*_) {
        if (_.pos >= _.src.len) {
            return;
        }
        const d = decodeUtf8At(_.src, _.pos);
        if (d.width == 0) {
            return;
        }
        _.pos += d.width;
        _.mark.index = _.pos;
        if (d.codepoint == '\n') {
            _.mark.line += 1;
            _.mark.col = 0;
        } else if (d.codepoint == '\r') {
            if (_.pos < _.src.len && _.src[_.pos] == '\n') {
                // Keep CRLF as a single line break on the `\n`
                _.mark.col += 1;
            } else {
                _.mark.line += 1;
                _.mark.col = 0;
            }
        } else {
            _.mark.col += 1;
        }
    }

    /// Advances the cursor by `count` characters.
    pub fn skipN(*_, count: usize) {
        let i: usize = 0;
        while (i < count) {
            _.skipChar();
            i += 1;
        }
    }

    /// Skips a single line break (`\r\n`, `\r`, or `\n`). Returns `true` if a break was consumed.
    pub fn skipLine(*_): bool {
        const c = _.peek0();
        if (c == '\r') {
            if (_.peekAt(1) == '\n') {
                _.skipChar();
                _.skipChar();
            } else {
                _.skipChar();
            }
            return true;
        }
        if (c == '\n') {
            _.skipChar();
            return true;
        }
        return false;
    }

    /// Skips a single line break and appends `\n` to the arena if a break was consumed.
    pub fn readLineToArena(*_): bool {
        const c = _.peek0();
        if (c == '\r') {
            if (_.peekAt(1) == '\n') {
                _.skipChar();
                _.skipChar();
            } else {
                _.skipChar();
            }
            _.arena.pushByte('\n');
            return true;
        }
        if (c == '\n') {
            _.skipChar();
            _.arena.pushByte('\n');
            return true;
        }
        return false;
    }

    /// Skips spaces (`' '`) only.
    pub fn skipSpaces(*_) {
        while (_.peek0() == ' ') {
            _.skipChar();
        }
    }

    /// Skips spaces and tabs (`' '` or `'\t'`).
    pub fn skipBlanks(*_) {
        while (isBlank(_.peek0())) {
            _.skipChar();
        }
    }

    /// Skips a `# ...` comment up to (but not including) the line break or EOF.
    pub fn skipComment(*_) {
        if (_.peek0() == '#') {
            while (!isBreakz(_.peek0())) {
                _.skipChar();
            }
        }
    }

    /// Checks whether the current position is at a document start indicator (`---` followed by blank/break/EOF).
    pub fn isDocumentStartIndicator(): bool {
        if (_.mark.col != 0) {
            return false;
        }
        return _.peek0() == '-'
            && _.peekAt(1) == '-'
            && _.peekAt(2) == '-'
            && isBlankOrBreakz(_.peekAt(3));
    }

    /// Checks whether the current position is at a document end indicator (`...` followed by blank/break/EOF).
    pub fn isDocumentEndIndicator(): bool {
        if (_.mark.col != 0) {
            return false;
        }
        return _.peek0() == '.'
            && _.peekAt(1) == '.'
            && _.peekAt(2) == '.'
            && isBlankOrBreakz(_.peekAt(3));
    }

    /// Scans a YAML directive (`%YAML major.minor` or `%TAG handle prefix`).
    /// Mirrors `Scanner::scan_directive`.
    pub fn scanDirective(*_): ScanTokenResult {
        const start_mark = _.mark;
        // Consume '%'
        _.skipChar();

        const name_res = _.scanDirectiveName(start_mark);
        if (!name_res.ok) {
            return ScanTokenResult.failure(name_res.err);
        }
        const name_bytes = _.arena.getSpan(name_res.span);

        if (bytesEq(name_bytes, "YAML")) {
            return _.scanVersionDirectiveValue(start_mark);
        }
        if (bytesEq(name_bytes, "TAG")) {
            return _.scanTagDirectiveValue(start_mark);
        }
        // Unknown directive: skip to end of line per YAML 1.2 (ignored)
        while (!isBreakz(_.peek0())) {
            _.skipChar();
        }
        return ScanTokenResult.failure(ScanError.new(start_mark, "while scanning a directive, found unknown directive name"));
    }

    /// Scans the directive name after `%`.
    pub fn scanDirectiveName(*_, start_mark: Marker): ScanSpanResult {
        const span_start = _.arena.beginSpan();
        while (isAlpha(_.peek0())) {
            _.arena.pushChar(_.peek0());
            _.skipChar();
        }
        const span = _.arena.endSpan(span_start);
        if (span.len == 0) {
            return ScanSpanResult {
                ok: false,
                span: StringSpan.empty(),
                err: ScanError.new(start_mark, "while scanning a directive, could not find expected directive name"),
            };
        }
        if (!isBlankOrBreakz(_.peek0())) {
            return ScanSpanResult {
                ok: false,
                span: StringSpan.empty(),
                err: ScanError.new(_.mark, "while scanning a directive, found unexpected non-alphabetical character"),
            };
        }
        return ScanSpanResult { ok: true, span: span, err: ScanError.none() };
    }

    /// Scans `major.minor` for a `%YAML` directive.
    pub fn scanVersionDirectiveValue(*_, start_mark: Marker): ScanTokenResult {
        _.skipBlanks();
        const major_res = _.scanVersionDirectiveNumber(start_mark);
        if (!major_res.ok) {
            return ScanTokenResult.failure(major_res.err);
        }
        if (_.peek0() != '.') {
            return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a %YAML directive, did not find expected digit or '.' character"));
        }
        _.skipChar();
        const minor_res = _.scanVersionDirectiveNumber(start_mark);
        if (!minor_res.ok) {
            return ScanTokenResult.failure(minor_res.err);
        }
        _.skipBlanks();
        _.skipComment();
        if (!isBreakz(_.peek0())) {
            return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a %YAML directive, did not find expected comment or line break"));
        }
        _.skipLine();
        return ScanTokenResult.success(Token.versionDirective(start_mark, major_res.value, minor_res.value));
    }

    /// Scans an unsigned decimal integer (up to 9 digits) for `%YAML` major/minor version.
    pub fn scanVersionDirectiveNumber(*_, start_mark: Marker): ScanNumberResult {
        let val: u32 = 0;
        let digits: usize = 0;
        while (isDigit(_.peek0())) {
            if (digits >= 9) {
                return ScanNumberResult {
                    ok: false,
                    value: 0,
                    err: ScanError.new(start_mark, "while scanning a %YAML directive, found extremely long version number"),
                };
            }
            val = val * 10 + (_.peek0() - '0');
            digits += 1;
            _.skipChar();
        }
        if (digits == 0) {
            return ScanNumberResult {
                ok: false,
                value: 0,
                err: ScanError.new(_.mark, "while scanning a %YAML directive, did not find expected version number"),
            };
        }
        return ScanNumberResult { ok: true, value: val, err: ScanError.none() };
    }

    /// Scans `handle prefix` for a `%TAG` directive.
    pub fn scanTagDirectiveValue(*_, start_mark: Marker): ScanTokenResult {
        _.skipBlanks();
        const handle_res = _.scanTagHandle(true, start_mark);
        if (!handle_res.ok) {
            return ScanTokenResult.failure(handle_res.err);
        }
        if (!isBlank(_.peek0())) {
            return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a %TAG directive, did not find expected whitespace"));
        }
        _.skipBlanks();
        const prefix_res = _.scanTagUri(true, start_mark);
        if (!prefix_res.ok) {
            return ScanTokenResult.failure(prefix_res.err);
        }
        if (!isBlankOrBreakz(_.peek0())) {
            return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a %TAG directive, did not find expected whitespace or line break"));
        }
        _.skipBlanks();
        _.skipComment();
        if (!isBreakz(_.peek0())) {
            return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a %TAG directive, did not find expected comment or line break"));
        }
        _.skipLine();
        return ScanTokenResult.success(Token.tagDirective(start_mark, handle_res.span, prefix_res.span));
    }

    /// Scans a tag handle (`!`, `!!`, or `!name!`).
    pub fn scanTagHandle(*_, directive: bool, start_mark: Marker): ScanSpanResult {
        if (_.peek0() != '!') {
            return ScanSpanResult {
                ok: false,
                span: StringSpan.empty(),
                err: ScanError.new(start_mark, "while scanning a tag, did not find expected '!'"),
            };
        }
        const span_start = _.arena.beginSpan();
        _.arena.pushByte('!');
        _.skipChar();
        while (isWordChar(_.peek0())) {
            _.arena.pushChar(_.peek0());
            _.skipChar();
        }
        if (_.peek0() == '!') {
            _.arena.pushByte('!');
            _.skipChar();
        } else if (directive && _.arena.len - span_start > 1) {
            return ScanSpanResult {
                ok: false,
                span: StringSpan.empty(),
                err: ScanError.new(_.mark, "while scanning a %TAG directive, did not find expected '!'"),
            };
        }
        return ScanSpanResult { ok: true, span: _.arena.endSpan(span_start), err: ScanError.none() };
    }

    /// Scans a tag URI (including `%XX` URI escapes).
    pub fn scanTagUri(*_, directive: bool, start_mark: Marker): ScanSpanResult {
        const span_start = _.arena.beginSpan();
        while (isUriChar(_.peek0())) {
            if (!directive && isFlow(_.peek0())) {
                break;
            }
            if (_.peek0() == '%') {
                const esc_ok = _.scanUriEscape(start_mark);
                if (!esc_ok.ok) {
                    return esc_ok;
                }
            } else {
                _.arena.pushChar(_.peek0());
                _.skipChar();
            }
        }
        const span = _.arena.endSpan(span_start);
        if (directive && span.len == 0) {
            return ScanSpanResult {
                ok: false,
                span: StringSpan.empty(),
                err: ScanError.new(start_mark, "while scanning a %TAG directive, did not find expected tag URI"),
            };
        }
        return ScanSpanResult { ok: true, span: span, err: ScanError.none() };
    }

    /// Decodes a single `%XX` hex escape sequence inside a tag URI.
    pub fn scanUriEscape(*_, start_mark: Marker): ScanSpanResult {
        // Consume '%'
        _.skipChar();
        const h1 = _.peek0();
        const h2 = _.peekAt(1);
        if (!isHex(h1) || !isHex(h2)) {
            return ScanSpanResult {
                ok: false,
                span: StringSpan.empty(),
                err: ScanError.new(start_mark, "while parsing a tag, did not find URI escaped octet"),
            };
        }
        const octet: u8 = @as(u8, @intCast((asHex(h1) << 4) | asHex(h2)));
        _.skipChar();
        _.skipChar();
        _.arena.pushByte(octet);
        return ScanSpanResult { ok: true, span: StringSpan.empty(), err: ScanError.none() };
    }

    /// Scans an anchor (`&name`) or alias (`*name`) token.
    /// Mirrors `Scanner::scan_anchor`.
    pub fn scanAnchor(*_, is_anchor: bool): ScanTokenResult {
        const start_mark = _.mark;
        // Consume '&' or '*'
        _.skipChar();
        const span_start = _.arena.beginSpan();
        while (isAnchorChar(_.peek0())) {
            _.arena.pushChar(_.peek0());
            _.skipChar();
        }
        const span = _.arena.endSpan(span_start);
        if (span.len == 0) {
            return ScanTokenResult.failure(ScanError.new(start_mark, "while scanning an anchor or alias, did not find expected alphabetic or numeric character"));
        }
        const c = _.peek0();
        if (!isBlankOrBreakz(c) && !isFlow(c) && c != '?' && c != ':' && c != '%' && c != '@' && c != '`') {
            return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning an anchor or alias, did not find expected whitespace or line break"));
        }
        if (is_anchor) {
            return ScanTokenResult.success(Token.withText(start_mark, TokenTypeKind.Anchor, span));
        }
        return ScanTokenResult.success(Token.withText(start_mark, TokenTypeKind.Alias, span));
    }

    /// Scans a YAML tag (`!<verbatim>`, `!!suffix`, `!handle!suffix`, or `!`).
    /// Mirrors `Scanner::scan_tag`.
    pub fn scanTag(*_): ScanTokenResult {
        const start_mark = _.mark;
        let handle = StringSpan.empty();
        let suffix = StringSpan.empty();

        // Verbatim tag: `!<...>`
        if (_.peekAt(1) == '<') {
            _.skipChar(); // '!'
            _.skipChar(); // '<'
            const suf_start = _.arena.beginSpan();
            while (_.peek0() != '>' && !isBreakz(_.peek0())) {
                if (_.peek0() == '%') {
                    const esc = _.scanUriEscape(start_mark);
                    if (!esc.ok) {
                        return ScanTokenResult.failure(esc.err);
                    }
                } else if (isUriChar(_.peek0())) {
                    _.arena.pushChar(_.peek0());
                    _.skipChar();
                } else {
                    return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a verbatim tag, found invalid character"));
                }
            }
            if (_.peek0() != '>') {
                return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a verbatim tag, did not find expected '>'"));
            }
            _.skipChar(); // '>'
            suffix = _.arena.endSpan(suf_start);
            if (suffix.len == 0) {
                return ScanTokenResult.failure(ScanError.new(start_mark, "while scanning a verbatim tag, found empty tag"));
            }
            return ScanTokenResult.success(Token.tagToken(start_mark, handle, suffix));
        }

        // Shorthand or non-specific tag
        const h_start = _.arena.beginSpan();
        _.arena.pushByte('!');
        _.skipChar(); // '!'
        while (isTagChar(_.peek0())) {
            _.arena.pushChar(_.peek0());
            _.skipChar();
        }
        if (_.peek0() == '!') {
            // Named or secondary handle: `!handle!` or `!!`
            _.arena.pushByte('!');
            _.skipChar();
            handle = _.arena.endSpan(h_start);
            const s_res = _.scanTagUri(false, start_mark);
            if (!s_res.ok) {
                return ScanTokenResult.failure(s_res.err);
            }
            suffix = s_res.span;
        } else {
            // Primary handle `!` + suffix (or bare `!`)
            const total_len = _.arena.len - h_start;
            if (total_len == 1) {
                handle = StringSpan.empty();
                suffix = _.arena.endSpan(h_start);
            } else {
                handle = StringSpan { start: h_start, len: 1 };
                suffix = StringSpan { start: h_start + 1, len: total_len - 1 };
            }
        }

        const next_c = _.peek0();
        if (!isBlankOrBreakz(next_c) && !isFlow(next_c)) {
            return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a tag, did not find expected whitespace or line break"));
        }
        return ScanTokenResult.success(Token.tagToken(start_mark, handle, suffix));
    }

    /// Scans a block scalar (`|` literal or `>` folded) with chomping and indentation indicator.
    /// Mirrors `Scanner::scan_block_scalar`.
    pub fn scanBlockScalar(*_, literal: bool, parent_indent: i64): ScanTokenResult {
        const start_mark = _.mark;
        // Consume '|' or '>'
        _.skipChar();

        let chomping = Chomping.Clip;
        let increment: i64 = 0;

        // Parse chomping and indentation indicators in either order
        if (_.peek0() == '+' || _.peek0() == '-') {
            if (_.peek0() == '+') {
                chomping = Chomping.Keep;
            } else {
                chomping = Chomping.Strip;
            }
            _.skipChar();
            if (isDigit(_.peek0())) {
                if (_.peek0() == '0') {
                    return ScanTokenResult.failure(ScanError.new(start_mark, "while scanning a block scalar, found an indentation indicator equal to 0"));
                }
                increment = @as(i64, @intCast(_.peek0() - '0'));
                _.skipChar();
            }
        } else if (isDigit(_.peek0())) {
            if (_.peek0() == '0') {
                return ScanTokenResult.failure(ScanError.new(start_mark, "while scanning a block scalar, found an indentation indicator equal to 0"));
            }
            increment = @as(i64, @intCast(_.peek0() - '0'));
            _.skipChar();
            if (_.peek0() == '+' || _.peek0() == '-') {
                if (_.peek0() == '+') {
                    chomping = Chomping.Keep;
                } else {
                    chomping = Chomping.Strip;
                }
                _.skipChar();
            }
        }

        // Skip trailing whitespace and optional comment on header line
        _.skipBlanks();
        if (_.peek0() == '#') {
            _.skipComment();
        }
        if (!isBreakz(_.peek0())) {
            return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a block scalar, did not find expected comment or line break"));
        }
        _.skipLine();

        const min_indent: i64 = if (parent_indent < 0) { 1 } else { parent_indent + 1 };
        let block_indent: i64 = 0;
        if (increment > 0) {
            block_indent = if (parent_indent < 0) { increment } else { parent_indent + increment };
        }

        const out_start = _.arena.beginSpan();
        let leading_blank = false;
        let trailing_newlines: usize = 0;
        let has_content = false;

        // Determine auto-indentation from first non-empty line if needed
        let empty_lines_before: usize = 0;
        if (block_indent == 0) {
            let max_empty_indent: i64 = 0;
            while (!_.isEof()) {
                let spaces: i64 = 0;
                while (_.peek0() == ' ') {
                    _.skipChar();
                    spaces += 1;
                }
                if (isBreak(_.peek0())) {
                    if (spaces > max_empty_indent) {
                        max_empty_indent = spaces;
                    }
                    _.skipLine();
                    empty_lines_before += 1;
                    continue;
                }
                if (_.isEof()) {
                    block_indent = min_indent;
                    break;
                }
                if (spaces < min_indent) {
                    // Block scalar is completely empty
                    block_indent = min_indent;
                    break;
                }
                if (spaces < max_empty_indent) {
                    return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a block scalar, found a leading all-space line with more spaces than the first non-empty line"));
                }
                block_indent = spaces;
                break;
            }
            if (block_indent == 0) {
                block_indent = min_indent;
            }
        }

        // Emit any leading empty lines
        let e_idx: usize = 0;
        while (e_idx < empty_lines_before) {
            _.arena.pushByte('\n');
            trailing_newlines += 1;
            e_idx += 1;
        }

        // Main block scalar body loop
        let first_line = true;
        while (!_.isEof()) {
            let col_now: i64 = @as(i64, @intCast(_.mark.col));
            if (!first_line) {
                while (col_now < block_indent && _.peek0() == ' ') {
                    _.skipChar();
                    col_now += 1;
                }
                if (isBreak(_.peek0())) {
                    _.skipLine();
                    trailing_newlines += 1;
                    continue;
                }
                if (_.isEof() || col_now < block_indent) {
                    break;
                }
                // Check for document boundary at column 0
                if (col_now == 0 && (_.isDocumentStartIndicator() || _.isDocumentEndIndicator())) {
                    break;
                }
            }
            first_line = false;

            if (col_now < block_indent) {
                break;
            }

            const cur_blank = isBlank(_.peek0());

            // Flush accumulated newlines between previous content line and this line
            if (has_content) {
                if (literal) {
                    let nl: usize = 0;
                    while (nl < trailing_newlines) {
                        _.arena.pushByte('\n');
                        nl += 1;
                    }
                } else {
                    // Folded scalar (`>`): single break between non-indented lines becomes space
                    if (trailing_newlines == 1 && !leading_blank && !cur_blank) {
                        _.arena.pushByte(' ');
                    } else if (leading_blank || cur_blank) {
                        let nl: usize = 0;
                        while (nl < trailing_newlines) {
                            _.arena.pushByte('\n');
                            nl += 1;
                        }
                    } else {
                        // Multiple breaks: fold the first break, emit remaining (trailing_newlines - 1)
                        let nl: usize = 1;
                        while (nl < trailing_newlines) {
                            _.arena.pushByte('\n');
                            nl += 1;
                        }
                    }
                }
                trailing_newlines = 0;
            } else if (trailing_newlines > 0) {
                // Leading empty lines were already pushed if auto-detected; if explicit indent, push now
                if (increment > 0) {
                    let nl: usize = 0;
                    while (nl < trailing_newlines) {
                        _.arena.pushByte('\n');
                        nl += 1;
                    }
                }
                trailing_newlines = 0;
            }

            leading_blank = cur_blank;
            has_content = true;

            // Read the content of this line
            while (!isBreakz(_.peek0())) {
                _.arena.pushChar(_.peek0());
                _.skipChar();
            }
            if (_.skipLine()) {
                trailing_newlines = 1;
            }
        }

        // Apply chomping to trailing newlines
        if (chomping == Chomping.Strip) {
            // Do not emit trailing newlines; if only empty lines existed, strip them
            if (!has_content) {
                _.arena.truncate(out_start);
            }
        } else if (chomping == Chomping.Clip) {
            if (has_content && trailing_newlines > 0) {
                _.arena.pushByte('\n');
            } else if (!has_content) {
                _.arena.truncate(out_start);
            }
        } else {
            // Chomping.Keep
            if (has_content) {
                let nl: usize = 0;
                while (nl < trailing_newlines) {
                    _.arena.pushByte('\n');
                    nl += 1;
                }
            }
        }

        const style = if (literal) { TScalarStyle.Literal } else { TScalarStyle.Folded };
        return ScanTokenResult.success(Token.scalar(start_mark, style, _.arena.endSpan(out_start)));
    }

    /// Scans a single-quoted (`'...'`) or double-quoted (`"..."`) flow scalar.
    /// Mirrors `Scanner::scan_flow_scalar`.
    pub fn scanFlowScalar(*_, single: bool): ScanTokenResult {
        const start_mark = _.mark;
        // Consume opening quote
        _.skipChar();

        const out_start = _.arena.beginSpan();

        while (true) {
            // Document indicators at col 0 inside quoted scalar are forbidden in YAML 1.2
            if (_.isDocumentStartIndicator() || _.isDocumentEndIndicator()) {
                return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a quoted scalar, found unexpected document indicator"));
            }
            if (_.isEof()) {
                return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a quoted scalar, found unexpected end of stream"));
            }

            let leading_blanks = false;
            while (!isBlankOrBreakz(_.peek0())) {
                const c = _.peek0();
                if (single && c == '\'' && _.peekAt(1) == '\'') {
                    // Escaped single quote `''`
                    _.arena.pushByte('\'');
                    _.skipChar();
                    _.skipChar();
                } else if (single && c == '\'') {
                    break;
                } else if (!single && c == '"') {
                    break;
                } else if (!single && c == '\\' && isBreak(_.peekAt(1))) {
                    // Escaped line break (line continuation)
                    _.skipChar();
                    _.skipLine();
                    leading_blanks = true;
                    break;
                } else if (!single && c == '\\') {
                    // Double-quoted escape sequence
                    _.skipChar();
                    const esc = _.peek0();
                    if (esc == '0') {
                        _.arena.pushByte(0);
                        _.skipChar();
                    } else if (esc == 'a') {
                        _.arena.pushByte(0x07);
                        _.skipChar();
                    } else if (esc == 'b') {
                        _.arena.pushByte(0x08);
                        _.skipChar();
                    } else if (esc == 't' || esc == '\t') {
                        _.arena.pushByte('\t');
                        _.skipChar();
                    } else if (esc == 'n') {
                        _.arena.pushByte('\n');
                        _.skipChar();
                    } else if (esc == 'v') {
                        _.arena.pushByte(0x0B);
                        _.skipChar();
                    } else if (esc == 'f') {
                        _.arena.pushByte(0x0C);
                        _.skipChar();
                    } else if (esc == 'r') {
                        _.arena.pushByte('\r');
                        _.skipChar();
                    } else if (esc == 'e') {
                        _.arena.pushByte(0x1B);
                        _.skipChar();
                    } else if (esc == ' ') {
                        _.arena.pushByte(' ');
                        _.skipChar();
                    } else if (esc == '"') {
                        _.arena.pushByte('"');
                        _.skipChar();
                    } else if (esc == '/') {
                        _.arena.pushByte('/');
                        _.skipChar();
                    } else if (esc == '\\') {
                        _.arena.pushByte('\\');
                        _.skipChar();
                    } else if (esc == 'N') {
                        _.arena.pushChar(UNICODE_NEL);
                        _.skipChar();
                    } else if (esc == '_') {
                        _.arena.pushChar(UNICODE_NBSP);
                        _.skipChar();
                    } else if (esc == 'L') {
                        _.arena.pushChar(UNICODE_LS);
                        _.skipChar();
                    } else if (esc == 'P') {
                        _.arena.pushChar(UNICODE_PS);
                        _.skipChar();
                    } else if (esc == 'x' || esc == 'u' || esc == 'U') {
                        const hex_len: usize = if (esc == 'x') { 2 } else if (esc == 'u') { 4 } else { 8 };
                        _.skipChar();
                        let val: u32 = 0;
                        let hi: usize = 0;
                        while (hi < hex_len) {
                            if (!isHex(_.peek0())) {
                                return ScanTokenResult.failure(ScanError.new(_.mark, "while parsing a quoted scalar, did not find expected hexadecimal number"));
                            }
                            val = (val << 4) | asHex(_.peek0());
                            _.skipChar();
                            hi += 1;
                        }
                        if ((val >= 0xD800 && val <= 0xDFFF) || val > 0x10FFFF) {
                            return ScanTokenResult.failure(ScanError.new(_.mark, "while parsing a quoted scalar, found invalid Unicode character escape code"));
                        }
                        _.arena.pushChar(val);
                    } else {
                        return ScanTokenResult.failure(ScanError.new(_.mark, "while parsing a quoted scalar, found unknown escape character"));
                    }
                } else {
                    _.arena.pushChar(c);
                    _.skipChar();
                }
            }

            // Check for closing quote
            if ((single && _.peek0() == '\'') || (!single && _.peek0() == '"')) {
                _.skipChar();
                break;
            }

            // Consume whitespace and line breaks (with YAML line folding)
            const ws_start = _.arena.len;
            let break_count: usize = 0;
            while (isBlank(_.peek0()) || isBreak(_.peek0())) {
                if (isBlank(_.peek0())) {
                    if (!leading_blanks) {
                        _.arena.pushChar(_.peek0());
                    }
                    _.skipChar();
                } else {
                    // Line break: discard trailing spaces before break
                    if (!leading_blanks) {
                        _.arena.truncate(ws_start);
                        leading_blanks = true;
                    }
                    _.skipLine();
                    break_count += 1;
                }
            }

            if (leading_blanks) {
                if (break_count == 1) {
                    _.arena.pushByte(' ');
                } else if (break_count > 1) {
                    let b_idx: usize = 1;
                    while (b_idx < break_count) {
                        _.arena.pushByte('\n');
                        b_idx += 1;
                    }
                }
            }
        }

        const style = if (single) { TScalarStyle.SingleQuoted } else { TScalarStyle.DoubleQuoted };
        return ScanTokenResult.success(Token.scalar(start_mark, style, _.arena.endSpan(out_start)));
    }

    /// Scans a plain (unquoted) YAML 1.2 scalar.
    /// Mirrors `Scanner::scan_plain_scalar`.
    pub fn scanPlainScalar(*_, flow_level: usize, indent: i64): ScanTokenResult {
        const start_mark = _.mark;
        const plain_indent: i64 = indent + 1;
        const out_start = _.arena.beginSpan();

        let leading_blanks = false;
        let ws_len_before: usize = out_start;
        let break_count: usize = 0;

        while (true) {
            if (_.isDocumentStartIndicator() || _.isDocumentEndIndicator()) {
                break;
            }
            if (_.peek0() == '#') {
                break;
            }

            let progressed = false;
            while (!isBlankOrBreakz(_.peek0())) {
                const c = _.peek0();
                // ':' followed by blank/break or flow indicator terminates plain scalar
                if (c == ':') {
                    const next_c = _.peekAt(1);
                    if (isBlankOrBreakz(next_c) || (flow_level > 0 && isFlow(next_c))) {
                        break;
                    }
                }
                if (flow_level > 0 && isFlow(c)) {
                    break;
                }

                // Flush pending folded whitespace / breaks
                if (leading_blanks) {
                    if (break_count == 1) {
                        _.arena.pushByte(' ');
                    } else if (break_count > 1) {
                        let b_idx: usize = 1;
                        while (b_idx < break_count) {
                            _.arena.pushByte('\n');
                            b_idx += 1;
                        }
                    }
                    leading_blanks = false;
                    break_count = 0;
                }

                _.arena.pushChar(c);
                _.skipChar();
                progressed = true;
            }

            if (!isBlankOrBreakz(_.peek0())) {
                break;
            }

            // Scan spaces and breaks
            ws_len_before = _.arena.len;
            while (isBlank(_.peek0()) || isBreak(_.peek0())) {
                if (isBlank(_.peek0())) {
                    if (leading_blanks && @as(i64, @intCast(_.mark.col)) < plain_indent && _.peek0() == '\t') {
                        return ScanTokenResult.failure(ScanError.new(_.mark, "while scanning a plain scalar, found a tab character that violates indentation"));
                    }
                    if (!leading_blanks) {
                        _.arena.pushChar(_.peek0());
                    }
                    _.skipChar();
                } else {
                    if (!leading_blanks) {
                        _.arena.truncate(ws_len_before);
                        leading_blanks = true;
                    }
                    _.skipLine();
                    break_count += 1;
                }
            }

            // Stop if we didn't fold onto an indented continuation line
            if (_.isEof()) {
                if (!leading_blanks) {
                    _.arena.truncate(ws_len_before);
                }
                break;
            }
            if (leading_blanks && flow_level == 0 && @as(i64, @intCast(_.mark.col)) < plain_indent) {
                break;
            }
            // Stop if next char is '#' after whitespace
            if (_.peek0() == '#') {
                if (!leading_blanks) {
                    _.arena.truncate(ws_len_before);
                }
                break;
            }
            // Stop if next char is ':' followed by blank/break/flow
            if (_.peek0() == ':') {
                const nc = _.peekAt(1);
                if (isBlankOrBreakz(nc) || (flow_level > 0 && isFlow(nc))) {
                    if (!leading_blanks) {
                        _.arena.truncate(ws_len_before);
                    }
                    break;
                }
            }
            // Stop if next char is flow indicator inside flow context
            if (flow_level > 0 && isFlow(_.peek0())) {
                if (!leading_blanks) {
                    _.arena.truncate(ws_len_before);
                }
                break;
            }
            if (!progressed && !leading_blanks) {
                break;
            }
        }

        return ScanTokenResult.success(Token.scalar(start_mark, TScalarStyle.Plain, _.arena.endSpan(out_start)));
    }
}
