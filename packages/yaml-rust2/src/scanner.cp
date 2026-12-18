// Full YAML 1.2 lexical Scanner state machine.
// Ported 1:1 from `yaml-rust2@0.13.2/src/scanner.rs` (`Scanner<T>`).

import {
    isZ,
    isBreak,
    isBreakz,
    isBlank,
    isBlankOrBreakz,
    isBom,
    isFlow,
} from "./char_traits.cp";

import {
    MAX_TOKEN_QUEUE,
    MAX_INDENT_DEPTH,
    TEncoding,
    TScalarStyle,
    Marker,
    ScanError,
    TokenTypeKind,
    Token,
    SimpleKey,
    Indent,
    StringSpan,
} from "./scanner_types.cp";

import { ScannerCore } from "./scanner_core.cp";

/// YAML 1.2 Scanner (`yaml_rust2::scanner::Scanner`).
///
/// Transforms a UTF-8 YAML source stream into a sequence of `Token`s with
/// full support for block/flow collections, simple keys, anchors/aliases,
/// tags, directives, comments, and all 5 scalar styles.
pub struct Scanner {
    pub core: ScannerCore,
    pub done: bool,
    pub flow_level: usize,
    pub tokens: [MAX_TOKEN_QUEUE]Token,
    pub tokens_head: usize,
    pub tokens_len: usize,
    pub tokens_parsed: usize,
    pub token_available: bool,
    pub indents: [MAX_INDENT_DEPTH]Indent,
    pub indents_len: usize,
    pub indent: i64,
    pub simple_key_allowed: bool,
    pub simple_keys: [MAX_INDENT_DEPTH]SimpleKey,
    pub simple_keys_len: usize,
    pub adjacent_value_allowed_at: usize,
    pub scan_err: ScanError,

    /// Creates a new `Scanner` from a YAML string (`Scanner::new`).
    pub static fn newFromStr(src: string): Scanner {
        return Scanner.newFromSlice(src);
    }

    /// Creates a new `Scanner` from a UTF-8 byte slice.
    pub static fn newFromSlice(src: []const u8): Scanner {
        let s = Scanner {
            core: ScannerCore.new(src),
            done: false,
            flow_level: 0,
            tokens: [Token.simple(Marker.start(), TokenTypeKind.None); MAX_TOKEN_QUEUE],
            tokens_head: 0,
            tokens_len: 0,
            tokens_parsed: 0,
            token_available: false,
            indents: [Indent.new(-1, false); MAX_INDENT_DEPTH],
            indents_len: 0,
            indent: -1,
            simple_key_allowed: true,
            simple_keys: [SimpleKey.new(Marker.start()); MAX_INDENT_DEPTH],
            simple_keys_len: 1,
            adjacent_value_allowed_at: 0,
            scan_err: ScanError.none(),
        };
        s.simple_keys[0] = SimpleKey.new(Marker.start());
        return s;
    }

    /// Returns a slice view of a token's `StringSpan`.
    pub fn getText(span: StringSpan): []const u8 {
        return _.core.getText(span);
    }

    /// Returns `true` if the scanner has encountered a `ScanError`.
    pub fn hasError(): bool {
        return _.scan_err.isActive();
    }

    /// Returns the recorded `ScanError` (if any).
    pub fn getError(): ScanError {
        return _.scan_err;
    }

    /// Returns the current cursor `Marker`.
    pub fn mark(): Marker {
        return _.core.mark;
    }

    /// Records a scan error and returns `false`.
    fn setError(*_, loc: Marker, info: string): bool {
        if (!_.scan_err.isActive()) {
            _.scan_err = ScanError.new(loc, info);
        }
        return false;
    }

    /// Records an existing `ScanError` and returns `false`.
    fn setScanError(*_, err: ScanError): bool {
        if (!_.scan_err.isActive()) {
            _.scan_err = err;
        }
        return false;
    }

    /// Compacts the token queue so `tokens_head == 0` when approaching capacity.
    fn compactTokens(*_) {
        if (_.tokens_head == 0) {
            return;
        }
        let i: usize = 0;
        while (i < _.tokens_len) {
            _.tokens[i] = _.tokens[_.tokens_head + i];
            i += 1;
        }
        _.tokens_head = 0;
    }

    /// Appends a token to the back of the token queue.
    fn pushToken(*_, tok: Token): bool {
        if (_.tokens_head + _.tokens_len >= MAX_TOKEN_QUEUE) {
            _.compactTokens();
        }
        if (_.tokens_len >= MAX_TOKEN_QUEUE) {
            return _.setError(tok.mark, "scanner token queue overflow");
        }
        _.tokens[_.tokens_head + _.tokens_len] = tok;
        _.tokens_len += 1;
        return true;
    }

    /// Inserts a token at logical index `idx` (0 = front of queue), shifting subsequent tokens right.
    fn insertToken(*_, idx: usize, tok: Token): bool {
        if (_.tokens_head + _.tokens_len >= MAX_TOKEN_QUEUE) {
            _.compactTokens();
        }
        if (_.tokens_len >= MAX_TOKEN_QUEUE) {
            return _.setError(tok.mark, "scanner token queue overflow");
        }
        if (idx >= _.tokens_len) {
            return _.pushToken(tok);
        }
        let i: usize = _.tokens_len;
        while (i > idx) {
            _.tokens[_.tokens_head + i] = _.tokens[_.tokens_head + i - 1];
            i -= 1;
        }
        _.tokens[_.tokens_head + idx] = tok;
        _.tokens_len += 1;
        return true;
    }

    /// Pops and returns the front token from the queue.
    fn popToken(*_): Token {
        const tok = _.tokens[_.tokens_head];
        _.tokens_head += 1;
        _.tokens_len -= 1;
        _.tokens_parsed += 1;
        if (_.tokens_len == 0) {
            _.tokens_head = 0;
        }
        return tok;
    }

    /// Returns `true` if more tokens must be fetched before the front token can be safely emitted.
    fn needMoreTokens(): bool {
        if (_.done) {
            return false;
        }
        if (_.tokens_len == 0) {
            return true;
        }
        // Check if any active simple key references the front token
        let i: usize = 0;
        while (i < _.simple_keys_len) {
            const sk = _.simple_keys[i];
            if (sk.possible && sk.token_number == _.tokens_parsed) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Peeks the next `Token` without consuming it. Returns `TokenTypeKind.None` on EOF/error.
    pub fn peekToken(*_): Token {
        if (_.scan_err.isActive()) {
            return Token.simple(_.core.mark, TokenTypeKind.None);
        }
        if (!_.token_available) {
            if (!_.fetchMoreTokens()) {
                return Token.simple(_.core.mark, TokenTypeKind.None);
            }
            _.token_available = true;
        }
        if (_.tokens_len == 0) {
            return Token.simple(_.core.mark, TokenTypeKind.None);
        }
        return _.tokens[_.tokens_head];
    }

    /// Consumes and returns the next `Token` (`Iterator::next`).
    pub fn nextToken(*_): Token {
        if (_.scan_err.isActive()) {
            return Token.simple(_.core.mark, TokenTypeKind.None);
        }
        if (!_.token_available) {
            if (!_.fetchMoreTokens()) {
                return Token.simple(_.core.mark, TokenTypeKind.None);
            }
        }
        if (_.tokens_len == 0) {
            _.token_available = false;
            return Token.simple(_.core.mark, TokenTypeKind.None);
        }
        const tok = _.popToken();
        _.token_available = false;
        return tok;
    }

    /// Fetches tokens until at least one safe token is ready at the front of the queue.
    pub fn fetchMoreTokens(*_): bool {
        while (_.needMoreTokens()) {
            if (!_.fetchNextToken()) {
                return false;
            }
        }
        return true;
    }

    /// Marks stale simple keys as no longer possible (or errors if a required simple key went stale).
    fn staleSimpleKeys(*_): bool {
        let i: usize = 0;
        while (i < _.simple_keys_len) {
            if (_.simple_keys[i].possible) {
                if (_.simple_keys[i].mark.line < _.core.mark.line
                    || _.simple_keys[i].mark.index + 1024 < _.core.mark.index)
                {
                    if (_.simple_keys[i].required) {
                        return _.setError(_.simple_keys[i].mark, "while scanning a simple key, could not find expected ':'");
                    }
                    _.simple_keys[i].possible = false;
                }
            }
            i += 1;
        }
        return true;
    }

    /// Saves a candidate simple key at the current token position.
    fn saveSimpleKey(*_): bool {
        const required = (_.flow_level == 0) && (_.indent == @as(i64, @intCast(_.core.mark.col)));
        if (_.simple_key_allowed) {
            if (!_.removeSimpleKey()) {
                return false;
            }
            if (_.simple_keys_len > 0) {
                const top = _.simple_keys_len - 1;
                _.simple_keys[top] = SimpleKey {
                    possible: true,
                    required: required,
                    token_number: _.tokens_parsed + _.tokens_len,
                    mark: _.core.mark,
                };
            }
        }
        return true;
    }

    /// Removes the top simple key candidate (erroring if it was required).
    fn removeSimpleKey(*_): bool {
        if (_.simple_keys_len == 0) {
            return true;
        }
        const top = _.simple_keys_len - 1;
        if (_.simple_keys[top].possible) {
            if (_.simple_keys[top].required) {
                return _.setError(_.simple_keys[top].mark, "while scanning a simple key, could not find expected ':'");
            }
            _.simple_keys[top].possible = false;
        }
        return true;
    }

    /// Increases flow nesting level and pushes a new simple key slot.
    fn increaseFlowLevel(*_): bool {
        if (_.simple_keys_len >= MAX_INDENT_DEPTH) {
            return _.setError(_.core.mark, "maximum flow nesting depth exceeded");
        }
        _.simple_keys[_.simple_keys_len] = SimpleKey.new(_.core.mark);
        _.simple_keys_len += 1;
        _.flow_level += 1;
        return true;
    }

    /// Decreases flow nesting level and pops the simple key slot.
    fn decreaseFlowLevel(*_) {
        if (_.flow_level > 0) {
            _.flow_level -= 1;
            if (_.simple_keys_len > 1) {
                _.simple_keys_len -= 1;
            }
        }
    }

    /// Pushes a new indentation level and emits `BlockSequenceStart` or `BlockMappingStart`.
    fn rollIndent(*_, col: i64, number: i64, kind: TokenTypeKind, m: Marker): bool {
        if (_.flow_level > 0) {
            return true;
        }
        if (_.indent < col) {
            if (_.indents_len >= MAX_INDENT_DEPTH) {
                return _.setError(m, "maximum indentation depth exceeded");
            }
            _.indents[_.indents_len] = Indent.new(_.indent, true);
            _.indents_len += 1;
            _.indent = col;
            const tok = Token.simple(m, kind);
            if (number < 0) {
                return _.pushToken(tok);
            }
            const num_u = @as(usize, @intCast(number));
            const idx = if (num_u >= _.tokens_parsed) { num_u - _.tokens_parsed } else { 0 };
            return _.insertToken(idx, tok);
        }
        return true;
    }

    /// Unwinds indentation stack down to `col`, emitting `BlockEnd` tokens as needed.
    fn unwindIndent(*_, col: i64): bool {
        if (_.flow_level > 0) {
            return true;
        }
        while (_.indent > col) {
            if (_.indents_len == 0) {
                _.indent = -1;
                break;
            }
            _.indents_len -= 1;
            const popped = _.indents[_.indents_len];
            _.indent = popped.indent;
            if (popped.needs_block_end) {
                if (!_.pushToken(Token.simple(_.core.mark, TokenTypeKind.BlockEnd))) {
                    return false;
                }
            }
        }
        return true;
    }

    /// Advances over whitespace, comments, and empty lines to the next significant character.
    fn scanToNextToken(*_): bool {
        while (true) {
            // Skip BOM at stream start
            if (_.core.mark.index == 0 && isBom(_.core.peek0())) {
                _.core.skipChar();
            }

            // Skip spaces (and tabs in flow context or after non-indentation whitespace)
            while (_.core.peek0() == ' ' || (_.core.peek0() == '\t' && (_.flow_level > 0 || !_.simple_key_allowed))) {
                _.core.skipChar();
            }

            // Skip comment
            if (_.core.peek0() == '#') {
                _.core.skipComment();
            }

            // Skip line break
            if (_.core.skipLine()) {
                if (_.flow_level == 0) {
                    _.simple_key_allowed = true;
                }
                continue;
            }

            break;
        }
        return true;
    }

    /// Fetches the next token(s) from the source stream (`Scanner::fetch_next_token`).
    fn fetchNextToken(*_): bool {
        // Emit StreamStart on first call
        if (_.tokens_parsed == 0 && _.tokens_len == 0 && _.core.mark.index == 0 && !_.done) {
            if (isBom(_.core.peek0())) {
                _.core.skipChar();
            }
            return _.fetchStreamStart();
        }

        if (!_.scanToNextToken()) {
            return false;
        }
        if (!_.staleSimpleKeys()) {
            return false;
        }
        if (!_.unwindIndent(@as(i64, @intCast(_.core.mark.col)))) {
            return false;
        }

        const c = _.core.peek0();
        if (isZ(c)) {
            return _.fetchStreamEnd();
        }

        // Directives at column 0
        if (_.core.mark.col == 0 && c == '%') {
            return _.fetchDirective();
        }

        // Document indicators at column 0
        if (_.core.isDocumentStartIndicator()) {
            return _.fetchDocumentIndicator(TokenTypeKind.DocumentStart);
        }
        if (_.core.isDocumentEndIndicator()) {
            return _.fetchDocumentIndicator(TokenTypeKind.DocumentEnd);
        }

        // Flow collection delimiters
        if (c == '[') {
            return _.fetchFlowCollectionStart(TokenTypeKind.FlowSequenceStart);
        }
        if (c == '{') {
            return _.fetchFlowCollectionStart(TokenTypeKind.FlowMappingStart);
        }
        if (c == ']') {
            return _.fetchFlowCollectionEnd(TokenTypeKind.FlowSequenceEnd);
        }
        if (c == '}') {
            return _.fetchFlowCollectionEnd(TokenTypeKind.FlowMappingEnd);
        }
        if (c == ',') {
            return _.fetchFlowEntry();
        }

        // Block sequence entry `-`
        if (c == '-' && isBlankOrBreakz(_.core.peekAt(1))) {
            return _.fetchBlockEntry();
        }

        // Complex mapping key `?`
        if (c == '?' && (_.flow_level > 0 || isBlankOrBreakz(_.core.peekAt(1)))) {
            return _.fetchKey();
        }

        // Mapping value `:`
        if (c == ':') {
            const next_c = _.core.peekAt(1);
            if (isBlankOrBreakz(next_c)
                || (_.flow_level > 0 && (isFlow(next_c) || _.core.mark.index == _.adjacent_value_allowed_at)))
            {
                return _.fetchValue();
            }
        }

        // Alias `*` and Anchor `&`
        if (c == '*') {
            return _.fetchAnchor(false);
        }
        if (c == '&') {
            return _.fetchAnchor(true);
        }

        // Tag `!`
        if (c == '!') {
            return _.fetchTag();
        }

        // Block scalars `|` and `>`
        if (c == '|' && _.flow_level == 0) {
            return _.fetchBlockScalar(true);
        }
        if (c == '>' && _.flow_level == 0) {
            return _.fetchBlockScalar(false);
        }

        // Quoted flow scalars
        if (c == '\'') {
            return _.fetchFlowScalar(true);
        }
        if (c == '"') {
            return _.fetchFlowScalar(false);
        }

        // Plain scalar check (disallow reserved indicators `@` and `` ` ``)
        if (c == '@' || c == '`') {
            return _.setError(_.core.mark, "while scanning for the next token, found character that cannot start any token");
        }

        return _.fetchPlainScalar();
    }

    fn fetchStreamStart(*_): bool {
        _.indent = -1;
        _.simple_key_allowed = true;
        return _.pushToken(Token.streamStart(_.core.mark, TEncoding.Utf8));
    }

    fn fetchStreamEnd(*_): bool {
        if (!_.unwindIndent(-1)) {
            return false;
        }
        if (!_.removeSimpleKey()) {
            return false;
        }
        _.simple_key_allowed = false;
        _.done = true;
        return _.pushToken(Token.simple(_.core.mark, TokenTypeKind.StreamEnd));
    }

    fn fetchDirective(*_): bool {
        if (!_.unwindIndent(-1)) {
            return false;
        }
        if (!_.removeSimpleKey()) {
            return false;
        }
        _.simple_key_allowed = false;
        const res = _.core.scanDirective();
        if (!res.ok) {
            return _.setScanError(res.err);
        }
        return _.pushToken(res.token);
    }

    fn fetchDocumentIndicator(*_, kind: TokenTypeKind): bool {
        if (!_.unwindIndent(-1)) {
            return false;
        }
        if (!_.removeSimpleKey()) {
            return false;
        }
        _.simple_key_allowed = false;
        const start_mark = _.core.mark;
        _.core.skipN(3);
        return _.pushToken(Token.simple(start_mark, kind));
    }

    fn fetchFlowCollectionStart(*_, kind: TokenTypeKind): bool {
        if (!_.saveSimpleKey()) {
            return false;
        }
        if (!_.increaseFlowLevel()) {
            return false;
        }
        _.simple_key_allowed = true;
        const start_mark = _.core.mark;
        _.core.skipChar();
        return _.pushToken(Token.simple(start_mark, kind));
    }

    fn fetchFlowCollectionEnd(*_, kind: TokenTypeKind): bool {
        if (!_.removeSimpleKey()) {
            return false;
        }
        _.decreaseFlowLevel();
        _.simple_key_allowed = false;
        const start_mark = _.core.mark;
        _.core.skipChar();
        _.adjacent_value_allowed_at = _.core.mark.index;
        return _.pushToken(Token.simple(start_mark, kind));
    }

    fn fetchFlowEntry(*_): bool {
        if (!_.removeSimpleKey()) {
            return false;
        }
        _.simple_key_allowed = true;
        const start_mark = _.core.mark;
        _.core.skipChar();
        return _.pushToken(Token.simple(start_mark, TokenTypeKind.FlowEntry));
    }

    fn fetchBlockEntry(*_): bool {
        if (_.flow_level == 0) {
            if (!_.simple_key_allowed) {
                return _.setError(_.core.mark, "block sequence entries are not allowed in this context");
            }
            if (!_.rollIndent(@as(i64, @intCast(_.core.mark.col)), -1, TokenTypeKind.BlockSequenceStart, _.core.mark)) {
                return false;
            }
        }
        if (!_.removeSimpleKey()) {
            return false;
        }
        _.simple_key_allowed = true;
        const start_mark = _.core.mark;
        _.core.skipChar();
        return _.pushToken(Token.simple(start_mark, TokenTypeKind.BlockEntry));
    }

    fn fetchKey(*_): bool {
        if (_.flow_level == 0) {
            if (!_.simple_key_allowed) {
                return _.setError(_.core.mark, "mapping keys are not allowed in this context");
            }
            if (!_.rollIndent(@as(i64, @intCast(_.core.mark.col)), -1, TokenTypeKind.BlockMappingStart, _.core.mark)) {
                return false;
            }
        }
        if (!_.removeSimpleKey()) {
            return false;
        }
        _.simple_key_allowed = (_.flow_level == 0);
        const start_mark = _.core.mark;
        _.core.skipChar();
        return _.pushToken(Token.simple(start_mark, TokenTypeKind.Key));
    }

    fn fetchValue(*_): bool {
        const top = if (_.simple_keys_len > 0) { _.simple_keys_len - 1 } else { 0 };
        const sk = _.simple_keys[top];
        if (sk.possible) {
            const idx = if (sk.token_number >= _.tokens_parsed) { sk.token_number - _.tokens_parsed } else { 0 };
            if (!_.insertToken(idx, Token.simple(sk.mark, TokenTypeKind.Key))) {
                return false;
            }
            if (!_.rollIndent(@as(i64, @intCast(sk.mark.col)), @as(i64, @intCast(sk.token_number)), TokenTypeKind.BlockMappingStart, sk.mark)) {
                return false;
            }
            _.simple_keys[top].possible = false;
            _.simple_key_allowed = false;
        } else {
            if (_.flow_level == 0) {
                if (!_.simple_key_allowed) {
                    return _.setError(_.core.mark, "mapping values are not allowed in this context");
                }
                if (!_.rollIndent(@as(i64, @intCast(_.core.mark.col)), -1, TokenTypeKind.BlockMappingStart, _.core.mark)) {
                    return false;
                }
            }
            _.simple_key_allowed = (_.flow_level == 0);
        }
        const start_mark = _.core.mark;
        _.core.skipChar();
        return _.pushToken(Token.simple(start_mark, TokenTypeKind.Value));
    }

    fn fetchAnchor(*_, is_anchor: bool): bool {
        if (!_.saveSimpleKey()) {
            return false;
        }
        _.simple_key_allowed = false;
        const res = _.core.scanAnchor(is_anchor);
        if (!res.ok) {
            return _.setScanError(res.err);
        }
        return _.pushToken(res.token);
    }

    fn fetchTag(*_): bool {
        if (!_.saveSimpleKey()) {
            return false;
        }
        _.simple_key_allowed = false;
        const res = _.core.scanTag();
        if (!res.ok) {
            return _.setScanError(res.err);
        }
        return _.pushToken(res.token);
    }

    fn fetchBlockScalar(*_, literal: bool): bool {
        if (!_.removeSimpleKey()) {
            return false;
        }
        _.simple_key_allowed = true;
        const res = _.core.scanBlockScalar(literal, _.indent);
        if (!res.ok) {
            return _.setScanError(res.err);
        }
        return _.pushToken(res.token);
    }

    fn fetchFlowScalar(*_, single: bool): bool {
        if (!_.saveSimpleKey()) {
            return false;
        }
        _.simple_key_allowed = false;
        const res = _.core.scanFlowScalar(single);
        if (!res.ok) {
            return _.setScanError(res.err);
        }
        _.adjacent_value_allowed_at = _.core.mark.index;
        return _.pushToken(res.token);
    }

    fn fetchPlainScalar(*_): bool {
        if (!_.saveSimpleKey()) {
            return false;
        }
        const start_line = _.core.mark.line;
        _.simple_key_allowed = false;
        const res = _.core.scanPlainScalar(_.flow_level, _.indent);
        if (!res.ok) {
            return _.setScanError(res.err);
        }
        if (_.flow_level == 0 && _.core.mark.line > start_line) {
            _.simple_key_allowed = true;
        }
        return _.pushToken(res.token);
    }
}
