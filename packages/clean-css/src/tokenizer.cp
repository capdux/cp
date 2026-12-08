// clean-css/src/tokenizer.cp — Full state-machine CSS tokenizer (mirrors lib/tokenizer/tokenize.js)
import { isSpace, isAlpha, isAlnum, isDigit, strEq, eqIgnoreCase, startsWith, endsWith, trim } from "cap:ascii";
import {
    TokenKind,
    SourceMeta,
    CssToken,
    deinitTokenList,
    isWhitespaceByte,
    isNewLineByte,
    startsWithIgnoreCase,
    containsSlice,
    inStringListIgnoreCase,
    MARKER_ASTERISK,
    MARKER_AT,
    MARKER_BACK_SLASH,
    MARKER_CARRIAGE_RETURN,
    MARKER_CLOSE_CURLY,
    MARKER_CLOSE_ROUND,
    MARKER_CLOSE_SQUARE,
    MARKER_COLON,
    MARKER_COMMA,
    MARKER_DOUBLE_QUOTE,
    MARKER_EXCLAMATION,
    MARKER_FORWARD_SLASH,
    MARKER_NEW_LINE,
    MARKER_OPEN_CURLY,
    MARKER_OPEN_ROUND,
    MARKER_OPEN_SQUARE,
    MARKER_SEMICOLON,
    MARKER_SINGLE_QUOTE,
    MARKER_SPACE,
    MARKER_TAB,
} from "./utils.cp";
import { CleanCssContext } from "./options.cp";
const std = @import("std");

// ---------------------------------------------------------------------------
// Tokenizer rule classification tables
// ---------------------------------------------------------------------------
pub const STANDALONE_AT_RULES: [3]string = [
    "@charset",
    "@import",
    "@namespace",
];

pub const BLOCK_RULES: [11]string = [
    "@-moz-document",
    "@document",
    "@-moz-keyframes",
    "@-ms-keyframes",
    "@-o-keyframes",
    "@-webkit-keyframes",
    "@keyframes",
    "@media",
    "@supports",
    "@container",
    "@layer",
];

pub const PAGE_MARGIN_BOXES: [16]string = [
    "@bottom-center",
    "@bottom-left",
    "@bottom-left-corner",
    "@bottom-right",
    "@bottom-right-corner",
    "@left-bottom",
    "@left-middle",
    "@left-top",
    "@right-bottom",
    "@right-middle",
    "@right-top",
    "@top-center",
    "@top-left",
    "@top-left-corner",
    "@top-right",
    "@top-right-corner",
];

pub const EXTRA_PAGE_BOXES: [6]string = [
    "@footnote",
    "@footnotes",
    "@left",
    "@page-float-bottom",
    "@page-float-top",
    "@right",
];

pub const IGNORE_START_COMMENT: string = "/* clean-css ignore:start */";
pub const IGNORE_END_COMMENT: string = "/* clean-css ignore:end */";

pub fn isStandaloneAtRule(text: string): bool {
    let kw = extractAtRuleKeyword(text);
    return inStringListIgnoreCase(kw, STANDALONE_AT_RULES[0..]);
}

pub fn isNestedBlockRule(text: string): bool {
    let kw = extractAtRuleKeyword(text);
    return inStringListIgnoreCase(kw, BLOCK_RULES[0..]);
}

pub fn isPageMarginBox(text: string): bool {
    let kw = extractAtRuleKeyword(text);
    return inStringListIgnoreCase(kw, PAGE_MARGIN_BOXES[0..])
        || inStringListIgnoreCase(kw, EXTRA_PAGE_BOXES[0..]);
}

pub fn isAtRuleBlock(text: string): bool {
    if (text.len == 0 || text[0] != '@') return false;
    return !isNestedBlockRule(text);
}

pub fn extractAtRuleKeyword(text: string): string {
    let t = trim(text);
    if (t.len == 0 || t[0] != '@') return "";
    let i: usize = 1;
    while (i < t.len) {
        let ch = t[i];
        if (isWhitespaceByte(ch) || ch == '(' || ch == '{' || ch == ';' || ch == '"' || ch == '\'') {
            break;
        }
        i += 1;
    }
    return t[0..i];
}

// ---------------------------------------------------------------------------
// Cursor state for line/column tracking
// ---------------------------------------------------------------------------
pub struct TokenizerCursor {
    pub source: string = "",
    pub source_name: string = "",
    pub index: usize = 0,
    pub line: usize = 1,
    pub column: usize = 0,

    pub static fn init(source: string, source_name: string): TokenizerCursor {
        return TokenizerCursor{
            source: source,
            source_name: source_name,
            index: 0,
            line: 1,
            column: 0,
        };
    }

    pub fn eof(): bool {
        return _.index >= _.source.len;
    }

    pub fn peek(): u8 {
        if (_.index >= _.source.len) return 0;
        return _.source[_.index];
    }

    pub fn peekAt(offset: usize): u8 {
        if (_.index + offset >= _.source.len) return 0;
        return _.source[_.index + offset];
    }

    pub fn meta(): SourceMeta {
        return SourceMeta.init(_.line, _.column, _.source_name);
    }

    pub fn advance(*_): u8 {
        if (_.index >= _.source.len) return 0;
        let ch = _.source[_.index];
        _.index += 1;
        if (ch == '\n') {
            _.line += 1;
            _.column = 0;
        } else {
            _.column += 1;
        }
        return ch;
    }

    pub fn skipWhitespace(*_) {
        while (!_.eof() && isWhitespaceByte(_.peek())) {
            * = _.advance();
        }
    }
}

// ---------------------------------------------------------------------------
// Top-level tokenize entry point
// ---------------------------------------------------------------------------
pub fn tokenize(
    allocator: std.mem.Allocator,
    source: string,
    context: *CleanCssContext,
): std.ArrayList(CssToken)! {
    let cursor = TokenizerCursor.init(source, context.source);
    return tokenizeBlock(allocator, *cursor, context, false);
}

// ---------------------------------------------------------------------------
// Recursive block tokenizer (handles top-level & nested @media/@keyframes/etc.)
// ---------------------------------------------------------------------------
fn tokenizeBlock(
    allocator: std.mem.Allocator,
    cursor: *TokenizerCursor,
    context: *CleanCssContext,
    is_nested: bool,
): std.ArrayList(CssToken)! {
    let tokens = std.ArrayList(CssToken).empty;
    errdefer deinitTokenList(allocator, *tokens);

    while (!cursor.eof()) {
        cursor.skipWhitespace();
        if (cursor.eof()) break;

        let ch = cursor.peek();

        // Closing brace ends a nested block
        if (ch == MARKER_CLOSE_CURLY) {
            if (is_nested) {
                * = cursor.advance();
                break;
            }
            // Stray closing brace at top-level: warn and skip
            let m = cursor.meta();
            let pos_str = m.formatPosition(allocator)?;
            defer allocator.free(pos_str);
            let warn_msg = std.fmt.allocPrint(allocator, "Unexpected '}}' at {s}.", .{pos_str})?;
            defer allocator.free(warn_msg);
            context.addWarning(allocator, warn_msg)?;
            * = cursor.advance();
            continue;
        }

        // Stray semicolon at block level
        if (ch == MARKER_SEMICOLON) {
            * = cursor.advance();
            continue;
        }

        // Comment or clean-css ignore block
        if (ch == MARKER_FORWARD_SLASH && cursor.peekAt(1) == MARKER_ASTERISK) {
            let start_meta = cursor.meta();
            let comment_str = readComment(allocator, cursor, context)?;
            defer allocator.free(comment_str);

            if (strEq(trim(comment_str), IGNORE_START_COMMENT)) {
                // Consume raw content until /* clean-css ignore:end */
                let raw_str = readRawUntilIgnoreEnd(allocator, cursor)?;
                defer allocator.free(raw_str);
                let raw_tok = CssToken.initOwnedLeaf(allocator, TokenKind.Raw, raw_str, start_meta)?;
                tokens.append(allocator, raw_tok)?;
            } else {
                let ctok = CssToken.initOwnedLeaf(allocator, TokenKind.Comment, comment_str, start_meta)?;
                ctok.is_special_comment = comment_str.len >= 3 && comment_str[2] == MARKER_EXCLAMATION;
                tokens.append(allocator, ctok)?;
            }
            continue;
        }

        // Read selector / at-rule header up to '{', ';', or '}'
        let header_meta = cursor.meta();
        let header_res = readHeader(allocator, cursor, context)?;
        defer allocator.free(header_res.text);

        // Emit any comments captured inside the header if header is empty
        let trimmed_header = trim(header_res.text);

        if (header_res.terminator == MARKER_SEMICOLON) {
            if (trimmed_header.len > 0 && trimmed_header[0] == MARKER_AT) {
                let at_tok = CssToken.initOwnedLeaf(allocator, TokenKind.AtRule, trimmed_header, header_meta)?;
                tokens.append(allocator, at_tok)?;
            }
            continue;
        }

        if (header_res.terminator == MARKER_OPEN_CURLY) {
            if (trimmed_header.len == 0) {
                // Empty selector block: skip matching body
                skipBalancedBlock(cursor);
                continue;
            }

            if (trimmed_header[0] == MARKER_AT) {
                if (isNestedBlockRule(trimmed_header)) {
                    let nb = CssToken.initContainer(TokenKind.NestedBlock, header_meta);
                    errdefer nb.deinit(allocator);
                    parseScopeList(allocator, trimmed_header, TokenKind.NestedBlockScope, header_meta, *nb.scopes)?;
                    let inner = tokenizeBlock(allocator, cursor, context, true)?;
                    nb.body = inner;
                    tokens.append(allocator, nb)?;
                } else {
                    // At-rule block like @font-face { ... } or @page { ... }
                    let ab = CssToken.initContainer(TokenKind.AtRuleBlock, header_meta);
                    errdefer ab.deinit(allocator);
                    let scope_tok = CssToken.initOwnedLeaf(allocator, TokenKind.AtRuleBlockScope, trimmed_header, header_meta)?;
                    ab.scopes.append(allocator, scope_tok)?;
                    let props = tokenizeDeclarations(allocator, cursor, context)?;
                    ab.body = props;
                    tokens.append(allocator, ab)?;
                }
            } else {
                // Regular CSS Rule: selectors { declarations }
                let rule = CssToken.initContainer(TokenKind.Rule, header_meta);
                errdefer rule.deinit(allocator);
                parseScopeList(allocator, trimmed_header, TokenKind.RuleScope, header_meta, *rule.scopes)?;
                let props = tokenizeDeclarations(allocator, cursor, context)?;
                rule.body = props;
                tokens.append(allocator, rule)?;
            }
            continue;
        }

        // EOF reached before terminator
        if (trimmed_header.len > 0) {
            if (trimmed_header[0] == MARKER_AT) {
                let at_tok = CssToken.initOwnedLeaf(allocator, TokenKind.AtRule, trimmed_header, header_meta)?;
                tokens.append(allocator, at_tok)?;
            } else {
                let pos_str = header_meta.formatPosition(allocator)?;
                defer allocator.free(pos_str);
                let warn_msg = std.fmt.allocPrint(allocator, "Broken rule '{s}' at {s}.", .{ trimmed_header, pos_str })?;
                defer allocator.free(warn_msg);
                context.addWarning(allocator, warn_msg)?;
            }
        }
    }

    return tokens;
}

// ---------------------------------------------------------------------------
// Read comment /* ... */
// ---------------------------------------------------------------------------
fn readComment(
    allocator: std.mem.Allocator,
    cursor: *TokenizerCursor,
    context: *CleanCssContext,
): string! {
    let start_meta = cursor.meta();
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);

    // Consume "/*"
    buf.append(allocator, cursor.advance())?;
    buf.append(allocator, cursor.advance())?;

    let closed = false;
    while (!cursor.eof()) {
        let ch = cursor.advance();
        buf.append(allocator, ch)?;
        if (ch == MARKER_ASTERISK && cursor.peek() == MARKER_FORWARD_SLASH) {
            buf.append(allocator, cursor.advance())?;
            closed = true;
            break;
        }
    }

    if (!closed) {
        let pos_str = start_meta.formatPosition(allocator)?;
        defer allocator.free(pos_str);
        let warn_msg = std.fmt.allocPrint(allocator, "Unclosed comment at {s}.", .{pos_str})?;
        defer allocator.free(warn_msg);
        context.addWarning(allocator, warn_msg)?;
    }

    return buf.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// Read raw content between ignore:start and ignore:end
// ---------------------------------------------------------------------------
fn readRawUntilIgnoreEnd(
    allocator: std.mem.Allocator,
    cursor: *TokenizerCursor,
): string! {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);

    while (!cursor.eof()) {
        if (cursor.peek() == MARKER_FORWARD_SLASH && cursor.peekAt(1) == MARKER_ASTERISK) {
            let rem = cursor.source[cursor.index..];
            if (startsWith(rem, IGNORE_END_COMMENT)) {
                let k: usize = 0;
                while (k < IGNORE_END_COMMENT.len) {
                    * = cursor.advance();
                    k += 1;
                }
                break;
            }
        }
        buf.append(allocator, cursor.advance())?;
    }

    return buf.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// Header reading (selector list or at-rule prelude)
// ---------------------------------------------------------------------------
struct HeaderResult {
    text: string,
    terminator: u8,
}

fn readHeader(
    allocator: std.mem.Allocator,
    cursor: *TokenizerCursor,
    context: *CleanCssContext,
): HeaderResult! {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);

    let in_single = false;
    let in_double = false;
    let escaped = false;
    let round_depth: i32 = 0;
    let square_depth: i32 = 0;
    let terminator: u8 = 0;

    while (!cursor.eof()) {
        let ch = cursor.peek();

        if (escaped) {
            buf.append(allocator, cursor.advance())?;
            escaped = false;
            continue;
        }

        if (ch == MARKER_BACK_SLASH) {
            buf.append(allocator, cursor.advance())?;
            escaped = true;
            continue;
        }

        if (in_single) {
            buf.append(allocator, cursor.advance())?;
            if (ch == MARKER_SINGLE_QUOTE) in_single = false;
            continue;
        }

        if (in_double) {
            buf.append(allocator, cursor.advance())?;
            if (ch == MARKER_DOUBLE_QUOTE) in_double = false;
            continue;
        }

        // Inline comment inside selector/at-rule header
        if (ch == MARKER_FORWARD_SLASH && cursor.peekAt(1) == MARKER_ASTERISK) {
            let c = readComment(allocator, cursor, context)?;
            allocator.free(c);
            // Insert space if needed to prevent token merging
            if (buf.items.len > 0 && !isWhitespaceByte(buf.items[buf.items.len - 1])) {
                buf.append(allocator, ' ')?;
            }
            continue;
        }

        if (ch == MARKER_SINGLE_QUOTE) {
            in_single = true;
            buf.append(allocator, cursor.advance())?;
            continue;
        }

        if (ch == MARKER_DOUBLE_QUOTE) {
            in_double = true;
            buf.append(allocator, cursor.advance())?;
            continue;
        }

        if (ch == MARKER_OPEN_ROUND) {
            round_depth += 1;
            buf.append(allocator, cursor.advance())?;
            continue;
        }

        if (ch == MARKER_CLOSE_ROUND) {
            if (round_depth > 0) round_depth -= 1;
            buf.append(allocator, cursor.advance())?;
            continue;
        }

        if (ch == MARKER_OPEN_SQUARE) {
            square_depth += 1;
            buf.append(allocator, cursor.advance())?;
            continue;
        }

        if (ch == MARKER_CLOSE_SQUARE) {
            if (square_depth > 0) square_depth -= 1;
            buf.append(allocator, cursor.advance())?;
            continue;
        }

        if (round_depth == 0 && square_depth == 0) {
            if (ch == MARKER_OPEN_CURLY || ch == MARKER_SEMICOLON) {
                terminator = cursor.advance();
                break;
            }
            if (ch == MARKER_CLOSE_CURLY) {
                terminator = MARKER_CLOSE_CURLY;
                break;
            }
        }

        buf.append(allocator, cursor.advance())?;
    }

    let text = buf.toOwnedSlice(allocator)?;
    return HeaderResult{ text: text, terminator: terminator };
}

// ---------------------------------------------------------------------------
// Split comma-separated selectors / media queries into scope tokens
// ---------------------------------------------------------------------------
fn parseScopeList(
    allocator: std.mem.Allocator,
    header: string,
    scope_kind: TokenKind,
    meta: SourceMeta,
    out_scopes: *std.ArrayList(CssToken),
)! {
    let in_single = false;
    let in_double = false;
    let escaped = false;
    let round_depth: i32 = 0;
    let square_depth: i32 = 0;
    let start: usize = 0;
    let i: usize = 0;

    while (i < header.len) {
        let ch = header[i];
        if (escaped) {
            escaped = false;
        } else if (ch == MARKER_BACK_SLASH) {
            escaped = true;
        } else if (in_single) {
            if (ch == MARKER_SINGLE_QUOTE) in_single = false;
        } else if (in_double) {
            if (ch == MARKER_DOUBLE_QUOTE) in_double = false;
        } else if (ch == MARKER_SINGLE_QUOTE) {
            in_single = true;
        } else if (ch == MARKER_DOUBLE_QUOTE) {
            in_double = true;
        } else if (ch == MARKER_OPEN_ROUND) {
            round_depth += 1;
        } else if (ch == MARKER_CLOSE_ROUND) {
            if (round_depth > 0) round_depth -= 1;
        } else if (ch == MARKER_OPEN_SQUARE) {
            square_depth += 1;
        } else if (ch == MARKER_CLOSE_SQUARE) {
            if (square_depth > 0) square_depth -= 1;
        } else if (ch == MARKER_COMMA && round_depth == 0 && square_depth == 0) {
            let seg = trim(header[start..i]);
            if (seg.len > 0) {
                let tok = CssToken.initOwnedLeaf(allocator, scope_kind, seg, meta)?;
                out_scopes.append(allocator, tok)?;
            }
            start = i + 1;
        }
        i += 1;
    }

    let tail = trim(header[start..]);
    if (tail.len > 0) {
        let tok = CssToken.initOwnedLeaf(allocator, scope_kind, tail, meta)?;
        out_scopes.append(allocator, tok)?;
    }
}

// ---------------------------------------------------------------------------
// Skip an empty or malformed balanced { ... } block
// ---------------------------------------------------------------------------
fn skipBalancedBlock(cursor: *TokenizerCursor) {
    let depth: i32 = 1;
    let in_single = false;
    let in_double = false;
    let escaped = false;

    while (!cursor.eof() && depth > 0) {
        let ch = cursor.advance();
        if (escaped) {
            escaped = false;
        } else if (ch == MARKER_BACK_SLASH) {
            escaped = true;
        } else if (in_single) {
            if (ch == MARKER_SINGLE_QUOTE) in_single = false;
        } else if (in_double) {
            if (ch == MARKER_DOUBLE_QUOTE) in_double = false;
        } else if (ch == MARKER_SINGLE_QUOTE) {
            in_single = true;
        } else if (ch == MARKER_DOUBLE_QUOTE) {
            in_double = true;
        } else if (ch == MARKER_OPEN_CURLY) {
            depth += 1;
        } else if (ch == MARKER_CLOSE_CURLY) {
            depth -= 1;
        }
    }
}

// ---------------------------------------------------------------------------
// Declaration block tokenizer: { prop: val1 val2 !important; ... }
// ---------------------------------------------------------------------------
fn tokenizeDeclarations(
    allocator: std.mem.Allocator,
    cursor: *TokenizerCursor,
    context: *CleanCssContext,
): std.ArrayList(CssToken)! {
    let props = std.ArrayList(CssToken).empty;
    errdefer deinitTokenList(allocator, *props);

    while (!cursor.eof()) {
        cursor.skipWhitespace();
        if (cursor.eof()) break;

        let ch = cursor.peek();

        if (ch == MARKER_CLOSE_CURLY) {
            * = cursor.advance();
            break;
        }

        if (ch == MARKER_SEMICOLON) {
            * = cursor.advance();
            continue;
        }

        // Comment inside declaration block
        if (ch == MARKER_FORWARD_SLASH && cursor.peekAt(1) == MARKER_ASTERISK) {
            let cmeta = cursor.meta();
            let cstr = readComment(allocator, cursor, context)?;
            defer allocator.free(cstr);
            if (strEq(trim(cstr), IGNORE_START_COMMENT)) {
                let raw_str = readRawUntilIgnoreEnd(allocator, cursor)?;
                defer allocator.free(raw_str);
                let raw_tok = CssToken.initOwnedLeaf(allocator, TokenKind.Raw, raw_str, cmeta)?;
                props.append(allocator, raw_tok)?;
            } else if (cstr.len >= 3 && cstr[2] == MARKER_EXCLAMATION) {
                let ctok = CssToken.initOwnedLeaf(allocator, TokenKind.Comment, cstr, cmeta)?;
                ctok.is_special_comment = true;
                props.append(allocator, ctok)?;
            }
            continue;
        }

        // Nested page margin box inside @page (e.g. @top-center { ... })
        if (ch == MARKER_AT) {
            let at_meta = cursor.meta();
            let h = readHeader(allocator, cursor, context)?;
            defer allocator.free(h.text);
            let th = trim(h.text);
            if (h.terminator == MARKER_OPEN_CURLY && th.len > 0) {
                let ab = CssToken.initContainer(TokenKind.AtRuleBlock, at_meta);
                errdefer ab.deinit(allocator);
                let sc = CssToken.initOwnedLeaf(allocator, TokenKind.AtRuleBlockScope, th, at_meta)?;
                ab.scopes.append(allocator, sc)?;
                ab.body = tokenizeDeclarations(allocator, cursor, context)?;
                props.append(allocator, ab)?;
            } else if (h.terminator == MARKER_SEMICOLON && th.len > 0) {
                let at_tok = CssToken.initOwnedLeaf(allocator, TokenKind.AtRule, th, at_meta)?;
                props.append(allocator, at_tok)?;
            }
            continue;
        }

        // Read property name up to ':', ';', or '}'
        let prop_meta = cursor.meta();
        let name_res = readPropertyName(allocator, cursor, context)?;
        defer allocator.free(name_res.text);

        let prop_name = trim(name_res.text);
        if (name_res.terminator != MARKER_COLON) {
            if (name_res.terminator == MARKER_CLOSE_CURLY) {
                break;
            }
            if (prop_name.len > 0) {
                let pos_str = prop_meta.formatPosition(allocator)?;
                defer allocator.free(pos_str);
                let warn_msg = std.fmt.allocPrint(allocator, "Invalid property '{s}' at {s}. Ignoring.", .{ prop_name, pos_str })?;
                defer allocator.free(warn_msg);
                context.addWarning(allocator, warn_msg)?;
            }
            continue;
        }

        if (prop_name.len == 0) {
            skipUntilDeclEnd(cursor);
            continue;
        }

        let is_custom_prop = startsWith(prop_name, "--");

        // Check for custom property block: --var: { ... }
        cursor.skipWhitespace();
        if (is_custom_prop && cursor.peek() == MARKER_OPEN_CURLY) {
            * = cursor.advance();
            let pb = CssToken.initContainer(TokenKind.PropertyBlock, prop_meta);
            errdefer pb.deinit(allocator);
            let name_tok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyName, prop_name, prop_meta)?;
            pb.scopes.append(allocator, name_tok)?;
            pb.body = tokenizeDeclarations(allocator, cursor, context)?;
            props.append(allocator, pb)?;
            continue;
        }

        // Read property value tokens up to ';', '}', or EOF
        let prop_tok = CssToken.initContainer(TokenKind.Property, prop_meta);
        errdefer prop_tok.deinit(allocator);

        let name_tok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyName, prop_name, prop_meta)?;
        prop_tok.body.append(allocator, name_tok)?;

        let ended_block = readPropertyValues(allocator, cursor, context, is_custom_prop, *prop_tok)?;

        // Only keep properties that have at least one value token (or custom property)
        if (prop_tok.body.items.len > 1 || is_custom_prop) {
            props.append(allocator, prop_tok)?;
        } else {
            prop_tok.deinit(allocator);
        }

        if (ended_block) {
            break;
        }
    }

    return props;
}

fn readPropertyName(
    allocator: std.mem.Allocator,
    cursor: *TokenizerCursor,
    context: *CleanCssContext,
): HeaderResult! {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);

    let escaped = false;
    let terminator: u8 = 0;

    while (!cursor.eof()) {
        let ch = cursor.peek();
        if (escaped) {
            buf.append(allocator, cursor.advance())?;
            escaped = false;
            continue;
        }
        if (ch == MARKER_BACK_SLASH) {
            buf.append(allocator, cursor.advance())?;
            escaped = true;
            continue;
        }
        if (ch == MARKER_FORWARD_SLASH && cursor.peekAt(1) == MARKER_ASTERISK) {
            let c = readComment(allocator, cursor, context)?;
            allocator.free(c);
            continue;
        }
        if (ch == MARKER_COLON || ch == MARKER_SEMICOLON || ch == MARKER_CLOSE_CURLY) {
            terminator = cursor.advance();
            break;
        }
        buf.append(allocator, cursor.advance())?;
    }

    let text = buf.toOwnedSlice(allocator)?;
    return HeaderResult{ text: text, terminator: terminator };
}

fn skipUntilDeclEnd(cursor: *TokenizerCursor) {
    let in_single = false;
    let in_double = false;
    let escaped = false;
    let depth: i32 = 0;

    while (!cursor.eof()) {
        let ch = cursor.peek();
        if (escaped) {
            * = cursor.advance();
            escaped = false;
            continue;
        }
        if (ch == MARKER_BACK_SLASH) {
            * = cursor.advance();
            escaped = true;
            continue;
        }
        if (in_single) {
            * = cursor.advance();
            if (ch == MARKER_SINGLE_QUOTE) in_single = false;
            continue;
        }
        if (in_double) {
            * = cursor.advance();
            if (ch == MARKER_DOUBLE_QUOTE) in_double = false;
            continue;
        }
        if (ch == MARKER_SINGLE_QUOTE) {
            in_single = true;
            * = cursor.advance();
            continue;
        }
        if (ch == MARKER_DOUBLE_QUOTE) {
            in_double = true;
            * = cursor.advance();
            continue;
        }
        if (ch == MARKER_OPEN_ROUND) {
            depth += 1;
            * = cursor.advance();
            continue;
        }
        if (ch == MARKER_CLOSE_ROUND) {
            if (depth > 0) depth -= 1;
            * = cursor.advance();
            continue;
        }
        if (depth == 0) {
            if (ch == MARKER_SEMICOLON) {
                * = cursor.advance();
                return;
            }
            if (ch == MARKER_CLOSE_CURLY) {
                return;
            }
        }
        * = cursor.advance();
    }
}

// ---------------------------------------------------------------------------
// Read property values into PropertyValue tokens inside prop_tok.body
// Returns true if '}' closed the enclosing declaration block
// ---------------------------------------------------------------------------
fn readPropertyValues(
    allocator: std.mem.Allocator,
    cursor: *TokenizerCursor,
    context: *CleanCssContext,
    is_custom_prop: bool,
    prop_tok: *CssToken,
): bool! {
    let cur = std.ArrayList(u8).empty;
    defer cur.deinit(allocator);

    let in_single = false;
    let in_double = false;
    let escaped = false;
    let round_depth: i32 = 0;
    let square_depth: i32 = 0;
    let val_meta = cursor.meta();
    let ended_block = false;

    while (!cursor.eof()) {
        let ch = cursor.peek();

        if (escaped) {
            cur.append(allocator, cursor.advance())?;
            escaped = false;
            continue;
        }

        if (ch == MARKER_BACK_SLASH) {
            cur.append(allocator, cursor.advance())?;
            escaped = true;
            continue;
        }

        if (in_single) {
            cur.append(allocator, cursor.advance())?;
            if (ch == MARKER_SINGLE_QUOTE) in_single = false;
            continue;
        }

        if (in_double) {
            cur.append(allocator, cursor.advance())?;
            if (ch == MARKER_DOUBLE_QUOTE) in_double = false;
            continue;
        }

        // Comment inside value
        if (ch == MARKER_FORWARD_SLASH && cursor.peekAt(1) == MARKER_ASTERISK) {
            let c = readComment(allocator, cursor, context)?;
            allocator.free(c);
            if (!is_custom_prop && round_depth == 0 && square_depth == 0 && cur.items.len > 0) {
                flushPropertyValueToken(allocator, cur.items, val_meta, prop_tok)?;
                cur.clearRetainingCapacity();
            }
            continue;
        }

        if (ch == MARKER_SINGLE_QUOTE) {
            if (cur.items.len == 0) val_meta = cursor.meta();
            in_single = true;
            cur.append(allocator, cursor.advance())?;
            continue;
        }

        if (ch == MARKER_DOUBLE_QUOTE) {
            if (cur.items.len == 0) val_meta = cursor.meta();
            in_double = true;
            cur.append(allocator, cursor.advance())?;
            continue;
        }

        if (ch == MARKER_OPEN_ROUND) {
            if (cur.items.len == 0) val_meta = cursor.meta();
            round_depth += 1;
            cur.append(allocator, cursor.advance())?;
            continue;
        }

        if (ch == MARKER_CLOSE_ROUND) {
            if (round_depth > 0) round_depth -= 1;
            cur.append(allocator, cursor.advance())?;
            continue;
        }

        if (ch == MARKER_OPEN_SQUARE) {
            if (cur.items.len == 0) val_meta = cursor.meta();
            square_depth += 1;
            cur.append(allocator, cursor.advance())?;
            continue;
        }

        if (ch == MARKER_CLOSE_SQUARE) {
            if (square_depth > 0) square_depth -= 1;
            cur.append(allocator, cursor.advance())?;
            continue;
        }

        if (round_depth == 0 && square_depth == 0) {
            if (ch == MARKER_SEMICOLON) {
                * = cursor.advance();
                break;
            }
            if (ch == MARKER_CLOSE_CURLY) {
                * = cursor.advance();
                ended_block = true;
                break;
            }

            // Custom properties preserve raw value string (trimmed) as a single token
            if (is_custom_prop) {
                if (cur.items.len == 0) val_meta = cursor.meta();
                cur.append(allocator, cursor.advance())?;
                continue;
            }

            // Delimiters ',' and '/' emit as separate value tokens in clean-css
            if (ch == MARKER_COMMA || ch == MARKER_FORWARD_SLASH) {
                if (cur.items.len > 0) {
                    flushPropertyValueToken(allocator, cur.items, val_meta, prop_tok)?;
                    cur.clearRetainingCapacity();
                }
                let sep_meta = cursor.meta();
                let sep_ch = cursor.advance();
                let sep_slice: [1]u8 = [sep_ch];
                let sep_tok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyValue, sep_slice[0..], sep_meta)?;
                prop_tok.body.append(allocator, sep_tok)?;
                continue;
            }

            // Whitespace splits property value tokens
            if (isWhitespaceByte(ch)) {
                * = cursor.advance();
                if (cur.items.len > 0) {
                    flushPropertyValueToken(allocator, cur.items, val_meta, prop_tok)?;
                    cur.clearRetainingCapacity();
                }
                continue;
            }
        }

        if (cur.items.len == 0) val_meta = cursor.meta();
        cur.append(allocator, cursor.advance())?;
    }

    if (cur.items.len > 0) {
        if (is_custom_prop) {
            let t = trim(cur.items);
            if (t.len > 0) {
                let vtok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyValue, t, val_meta)?;
                prop_tok.body.append(allocator, vtok)?;
            }
        } else {
            flushPropertyValueToken(allocator, cur.items, val_meta, prop_tok)?;
        }
    }

    return ended_block;
}

// Flush accumulated value token, separating trailing "!important" if attached (e.g. "red!important")
fn flushPropertyValueToken(
    allocator: std.mem.Allocator,
    raw: string,
    meta: SourceMeta,
    prop_tok: *CssToken,
)! {
    let t = trim(raw);
    if (t.len == 0) return;

    // Check if token is "!important" (case-insensitive)
    if (eqIgnoreCase(t, "!important")) {
        prop_tok.is_important = true;
        let vtok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyValue, "!important", meta)?;
        prop_tok.body.append(allocator, vtok)?;
        return;
    }

    // Check if token ends with "!important" attached without space (e.g. "10px!important")
    if (t.len > 10 && eqIgnoreCase(t[(t.len - 10)..], "!important")) {
        let prefix = trim(t[0..(t.len - 10)]);
        if (prefix.len > 0) {
            let ptok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyValue, prefix, meta)?;
            prop_tok.body.append(allocator, ptok)?;
        }
        prop_tok.is_important = true;
        let itok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyValue, "!important", meta)?;
        prop_tok.body.append(allocator, itok)?;
        return;
    }

    // Check if previous token was lone "!" and current is "important"
    if (eqIgnoreCase(t, "important") && prop_tok.body.items.len > 1) {
        let last_idx = prop_tok.body.items.len - 1;
        if (strEq(prop_tok.body.items[last_idx].value, "!")) {
            prop_tok.body.items[last_idx].setValue(allocator, "!important")?;
            prop_tok.is_important = true;
            return;
        }
    }

    let vtok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyValue, t, meta)?;
    prop_tok.body.append(allocator, vtok)?;
}
