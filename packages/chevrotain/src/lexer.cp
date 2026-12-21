// Chevrotain Lexer engine: single-mode & multi-mode lexing, anchored regex/literal/custom matching,
// start-char dispatch optimization, LONGER_ALT, SKIPPED/named groups, and line/column tracking.
import { strEq, isDigit, isAlpha, isSpace, isHexDigit } from "cap:ascii";
import {
    TokenType,
    IToken,
    TokenPattern,
    PatternKind,
    BuiltinCharClass,
    LEXER_SKIPPED,
    LEXER_NA_PATTERN,
    EOF_TOKEN_IDX,
    INVALID_OFFSET,
    TriBool,
    asciiLower,
    matchesLiteralAt,
    matchBuiltinCharClass,
    createTokenInstance,
} from "./tokens.cp";
const std = @import("std");

/// Position tracking granularity matching upstream Chevrotain `positionTracking`.
pub enum PositionTracking {
    full,
    onlyStart,
    onlyOffset,
}

/// Lexer definition error categories matching upstream `LexerDefinitionErrorType`.
pub enum LexerDefinitionErrorType {
    MISSING_PATTERN,
    INVALID_PATTERN,
    EOI_ANCHOR_FOUND,
    UNSUPPORTED_FLAGS_FOUND,
    DUPLICATE_PATTERNS_FOUND,
    INVALID_GROUP_TYPE_FOUND,
    PUSH_MODE_DOES_NOT_EXIST,
    MULTI_MODE_LEXER_WITHOUT_DEFAULT_MODE,
    MULTI_MODE_LEXER_WITHOUT_MODES_PROPERTY,
    MULTI_MODE_LEXER_DEFAULT_MODE_VALUE_DOES_NOT_EXIST,
    LEXER_DEFINITION_CANNOT_CONTAIN_UNDEFINED,
    SOI_ANCHOR_FOUND,
    EMPTY_MATCH_PATTERN,
    NO_LINE_BREAKS_FLAGS,
    UNREACHABLE_PATTERN,
    IDENTIFY_TERMINATOR,
    CUSTOM_LINE_BREAK,
    MISSING_LINE_TERMINATOR_OPTIMIZATION,
}

/// Diagnostic error produced during lexer definition validation.
pub struct ILexerDefinitionError {
    message: string = "",
    err_type: LexerDefinitionErrorType = .INVALID_PATTERN,
    token_type_name: string = "",
}

/// Runtime lexing error for unrecognized characters in input text.
pub struct ILexingError {
    offset: usize = 0,
    line: usize = 0,
    column: usize = 0,
    length: usize = 0,
    message: string = "",
}

/// Named group bucket storing tokens belonging to a custom `GROUP`.
pub struct TokenGroupEntry {
    name: string = "",
    tokens: std.ArrayListUnmanaged(IToken) = .empty,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.tokens.deinit(allocator);
    }
}

/// Complete output of `Lexer.tokenize`.
pub struct ILexingResult {
    allocator: std.mem.Allocator,
    tokens: std.ArrayListUnmanaged(IToken) = .empty,
    groups: std.ArrayListUnmanaged(TokenGroupEntry) = .empty,
    errors: std.ArrayListUnmanaged(ILexingError) = .empty,
    owned_messages: std.ArrayListUnmanaged(string) = .empty,

    static fn init(allocator: std.mem.Allocator): ILexingResult {
        return ILexingResult{
            allocator: allocator,
            tokens: .empty,
            groups: .empty,
            errors: .empty,
            owned_messages: .empty,
        };
    }

    fn deinit(*_) {
        _.tokens.deinit(_.allocator);
        for (*g of _.groups.items) {
            g.deinit(_.allocator);
        }
        _.groups.deinit(_.allocator);
        _.errors.deinit(_.allocator);
        for (msg of _.owned_messages.items) {
            unsafe { _.allocator.free(msg); }
        }
        _.owned_messages.deinit(_.allocator);
    }

    /// Looks up tokens captured in a named custom group (e.g. "comments").
    fn getGroup(group_name: string): []const IToken {
        for (g of _.groups.items) {
            if (strEq(g.name, group_name)) {
                return g.tokens.items;
            }
        }
        return [];
    }

    /// Appends a token to a named custom group, creating the group entry if needed.
    fn appendToGroup(*_, group_name: string, tok: IToken)! {
        for (*g of _.groups.items) {
            if (strEq(g.name, group_name)) {
                try g.tokens.append(_.allocator, tok);
                return;
            }
        }
        let entry = TokenGroupEntry{ name: group_name, tokens: .empty };
        try entry.tokens.append(_.allocator, tok);
        try _.groups.append(_.allocator, entry);
    }
}

/// Error message provider interface for lexer errors.
pub struct DefaultLexerErrorProvider {
    static fn buildUnexpectedCharactersMessage(
        allocator: std.mem.Allocator,
        full_text: string,
        start_offset: usize,
        length: usize,
        line: usize,
        column: usize,
    ): string! {
        let end_off = start_offset + length;
        if (end_off > full_text.len) end_off = full_text.len;
        const snippet = if (start_offset < end_off) full_text[start_offset..end_off] else "";
        if (line > 0 && column > 0) {
            return try std.fmt.allocPrint(
                allocator,
                "unexpected character: ->{s}<- at offset: {d}, skipped {d} characters (line: {d}, column: {d}).",
                .{ snippet, start_offset, length, line, column },
            );
        }
        return try std.fmt.allocPrint(
            allocator,
            "unexpected character: ->{s}<- at offset: {d}, skipped {d} characters.",
            .{ snippet, start_offset, length },
        );
    }

    static fn buildUnableToPopLexerModeMessage(
        allocator: std.mem.Allocator,
        token: IToken,
    ): string! {
        return try std.fmt.allocPrint(
            allocator,
            "Unable to pop Lexer Mode after encountering Token ->{s}<- The Mode Stack is empty",
            .{ token.image },
        );
    }
}

/// Alias matching upstream `defaultLexerErrorProvider`.
pub const defaultLexerErrorProvider = DefaultLexerErrorProvider;

/// A single mode definition in a multi-mode lexer.
pub struct LexerModeDefinition {
    name: string = "",
    tokens: []const TokenType = [],
}

/// Multi-mode lexer definition matching upstream `IMultiModeLexerDefinition`.
pub struct MultiModeLexerDefinition {
    defaultMode: string = "",
    modes: []const LexerModeDefinition = [],
}

/// Configuration options for `Lexer`.
pub struct ILexerConfig {
    positionTracking: PositionTracking = .full,
    ensureOptimizations: bool = false,
    safeMode: bool = false,
    skipValidations: bool = false,
    recoveryEnabled: bool = true,
    traceInitPerf: bool = false,
}

/// Default lexer configuration.
pub const DEFAULT_LEXER_CONFIG: ILexerConfig = ILexerConfig{};

// ============================================================================
// Anchored Regex Subset Matcher Engine (pure CP, zero external dependencies)
// ============================================================================

/// Atom kinds inside our anchored regex matcher.
enum RegexAtomKind {
    LiteralChar,
    AnyChar,
    CharSet,
    EscapeDigit,
    EscapeNonDigit,
    EscapeWord,
    EscapeNonWord,
    EscapeSpace,
    EscapeNonSpace,
    Group,
}

/// Single parsed regex unit (atom + quantifier).
struct RegexNode {
    kind: RegexAtomKind = .LiteralChar,
    ch: u8 = 0,
    /// For CharSet: slice of pattern inside `[...]` and whether negated.
    set_start: usize = 0,
    set_end: usize = 0,
    negated: bool = false,
    /// For Group: slice of inner pattern inside `(...)`.
    group_start: usize = 0,
    group_end: usize = 0,
    /// Quantifier bounds `[min_rep, max_rep]`. `max_rep == maxInt(usize)` means unbounded.
    min_rep: usize = 1,
    max_rep: usize = 1,
    lazy: bool = false,
}

fn isWordChar(c: u8): bool {
    return isAlpha(c) || isDigit(c) || c == '_';
}

fn parseHexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

struct UnescapeResult {
    ch: u8,
    next: usize,
}

fn unescapeChar(pat: string, idx: usize): UnescapeResult {
    if (idx >= pat.len) return UnescapeResult{ ch: '\\', next: idx };
    const c = pat[idx];
    switch (c) {
        'n' => return UnescapeResult{ ch: '\n', next: idx + 1 },
        'r' => return UnescapeResult{ ch: '\r', next: idx + 1 },
        't' => return UnescapeResult{ ch: '\t', next: idx + 1 },
        'f' => return UnescapeResult{ ch: 0x0C, next: idx + 1 },
        'v' => return UnescapeResult{ ch: 0x0B, next: idx + 1 },
        '0' => return UnescapeResult{ ch: 0, next: idx + 1 },
        'x' => {
            if (idx + 2 < pat.len) {
                if (hi := parseHexNibble(pat[idx + 1])) {
                    if (lo := parseHexNibble(pat[idx + 2])) {
                        return UnescapeResult{ ch: (hi << 4) | lo, next: idx + 3 };
                    }
                }
            }
            return UnescapeResult{ ch: 'x', next: idx + 1 };
        },
        else => return UnescapeResult{ ch: c, next: idx + 1 },
    }
}

/// Matches a single byte against a bracket character class body `pat[set_start..set_end]`.
fn matchCharSet(
    pat: string,
    set_start: usize,
    set_end: usize,
    negated: bool,
    ch: u8,
    case_insensitive: bool,
): bool {
    let i = set_start;
    let found = false;
    const cmp_ch = if (case_insensitive) asciiLower(ch) else ch;

    while (i < set_end) {
        let item_is_class = false;
        let class_matched = false;
        let low_byte: u8 = 0;

        if (pat[i] == '\\' && i + 1 < set_end) {
            const esc = pat[i + 1];
            if (esc == 'd') {
                item_is_class = true;
                class_matched = isDigit(ch);
                i += 2;
            } else if (esc == 'D') {
                item_is_class = true;
                class_matched = !isDigit(ch);
                i += 2;
            } else if (esc == 'w') {
                item_is_class = true;
                class_matched = isWordChar(ch);
                i += 2;
            } else if (esc == 'W') {
                item_is_class = true;
                class_matched = !isWordChar(ch);
                i += 2;
            } else if (esc == 's') {
                item_is_class = true;
                class_matched = isSpace(ch);
                i += 2;
            } else if (esc == 'S') {
                item_is_class = true;
                class_matched = !isSpace(ch);
                i += 2;
            } else {
                const pair = unescapeChar(pat, i + 1);
                low_byte = pair.ch;
                i = pair.next;
            }
        } else {
            low_byte = pat[i];
            i += 1;
        }

        if (item_is_class) {
            if (class_matched) {
                found = true;
                break;
            }
            continue;
        }

        // Check for range `a-z`
        if (i + 1 < set_end && pat[i] == '-') {
            i += 1; // skip '-'
            let high_byte: u8 = 0;
            if (pat[i] == '\\' && i + 1 < set_end) {
                const pair2 = unescapeChar(pat, i + 1);
                high_byte = pair2.ch;
                i = pair2.next;
            } else {
                high_byte = pat[i];
                i += 1;
            }
            if (case_insensitive) {
                const lo = asciiLower(low_byte);
                const hi = asciiLower(high_byte);
                if (cmp_ch >= lo && cmp_ch <= hi) {
                    found = true;
                    break;
                }
            } else {
                if (ch >= low_byte && ch <= high_byte) {
                    found = true;
                    break;
                }
            }
        } else {
            const target = if (case_insensitive) asciiLower(low_byte) else low_byte;
            if (cmp_ch == target) {
                found = true;
                break;
            }
        }
    }

    return if (negated) !found else found;
}

/// Checks if a single non-group atom matches `text[pos]`.
fn matchSingleAtom(
    pat: string,
    node: RegexNode,
    ch: u8,
    case_insensitive: bool,
): bool {
    return switch (node.kind) {
        .LiteralChar => if (case_insensitive) asciiLower(ch) == asciiLower(node.ch) else ch == node.ch,
        .AnyChar => ch != '\n' && ch != '\r',
        .CharSet => matchCharSet(pat, node.set_start, node.set_end, node.negated, ch, case_insensitive),
        .EscapeDigit => isDigit(ch),
        .EscapeNonDigit => !isDigit(ch),
        .EscapeWord => isWordChar(ch),
        .EscapeNonWord => !isWordChar(ch),
        .EscapeSpace => isSpace(ch),
        .EscapeNonSpace => !isSpace(ch),
        .Group => false,
    };
}

struct UintParseResult {
    val: usize,
    next: usize,
}

/// Parses a decimal integer from `pat[start..end]`, returning `(value, next_pos)`.
fn parseUintInPattern(pat: string, start: usize, end: usize): UintParseResult {
    let pos = start;
    let val: usize = 0;
    while (pos < end && isDigit(pat[pos])) : (pos += 1) {
        val = val * 10 + @as(usize, pat[pos] - '0');
    }
    return UintParseResult{ val: val, next: pos };
}

/// Finds the matching `)` for an opening `(` at `open_idx`, respecting escapes and `[...]`.
fn findMatchingParen(pat: string, open_idx: usize, end: usize): usize? {
    let depth: usize = 1;
    let i = open_idx + 1;
    let in_class = false;
    while (i < end) : (i += 1) {
        if (pat[i] == '\\') {
            i += 1;
            continue;
        }
        if (in_class) {
            if (pat[i] == ']') in_class = false;
            continue;
        }
        if (pat[i] == '[') {
            in_class = true;
        } else if (pat[i] == '(') {
            depth += 1;
        } else if (pat[i] == ')') {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

/// Finds the matching `]` for an opening `[` at `open_idx`, respecting escapes.
fn findMatchingBracket(pat: string, open_idx: usize, end: usize): usize? {
    let i = open_idx + 1;
    if (i < end && pat[i] == '^') i += 1;
    if (i < end && pat[i] == ']') i += 1; // literal ']' at start of class
    while (i < end) : (i += 1) {
        if (pat[i] == '\\') {
            i += 1;
            continue;
        }
        if (pat[i] == ']') return i;
    }
    return null;
}

/// Parses a single sequence (no top-level `|`) in `pat[start..end]` into a fixed node buffer.
fn parseRegexSequence(
    pat: string,
    start: usize,
    end: usize,
    out_nodes: *[64]RegexNode,
): usize {
    let count: usize = 0;
    let i = start;
    while (i < end && count < 64) {
        let node = RegexNode{};
        const c = pat[i];
        if (c == '\\' && i + 1 < end) {
            const esc = pat[i + 1];
            if (esc == 'd') {
                node.kind = .EscapeDigit;
                i += 2;
            } else if (esc == 'D') {
                node.kind = .EscapeNonDigit;
                i += 2;
            } else if (esc == 'w') {
                node.kind = .EscapeWord;
                i += 2;
            } else if (esc == 'W') {
                node.kind = .EscapeNonWord;
                i += 2;
            } else if (esc == 's') {
                node.kind = .EscapeSpace;
                i += 2;
            } else if (esc == 'S') {
                node.kind = .EscapeNonSpace;
                i += 2;
            } else {
                const pair = unescapeChar(pat, i + 1);
                node.kind = .LiteralChar;
                node.ch = pair.ch;
                i = pair.next;
            }
        } else if (c == '.') {
            node.kind = .AnyChar;
            i += 1;
        } else if (c == '[') {
            if (close_idx := findMatchingBracket(pat, i, end)) {
                let body_start = i + 1;
                let neg = false;
                if (body_start < close_idx && pat[body_start] == '^') {
                    neg = true;
                    body_start += 1;
                }
                node.kind = .CharSet;
                node.set_start = body_start;
                node.set_end = close_idx;
                node.negated = neg;
                i = close_idx + 1;
            } else {
                node.kind = .LiteralChar;
                node.ch = '[';
                i += 1;
            }
        } else if (c == '(') {
            if (close_idx := findMatchingParen(pat, i, end)) {
                let grp_start = i + 1;
                // Handle non-capturing group `(?:...)`
                if (grp_start + 1 < close_idx && pat[grp_start] == '?' && pat[grp_start + 1] == ':') {
                    grp_start += 2;
                }
                node.kind = .Group;
                node.group_start = grp_start;
                node.group_end = close_idx;
                i = close_idx + 1;
            } else {
                node.kind = .LiteralChar;
                node.ch = '(';
                i += 1;
            }
        } else {
            node.kind = .LiteralChar;
            node.ch = c;
            i += 1;
        }

        // Parse optional quantifier
        if (i < end) {
            const q = pat[i];
            if (q == '*') {
                node.min_rep = 0;
                node.max_rep = std.math.maxInt(usize);
                i += 1;
                if (i < end && pat[i] == '?') {
                    node.lazy = true;
                    i += 1;
                }
            } else if (q == '+') {
                node.min_rep = 1;
                node.max_rep = std.math.maxInt(usize);
                i += 1;
                if (i < end && pat[i] == '?') {
                    node.lazy = true;
                    i += 1;
                }
            } else if (q == '?') {
                node.min_rep = 0;
                node.max_rep = 1;
                i += 1;
                if (i < end && pat[i] == '?') {
                    node.lazy = true;
                    i += 1;
                }
            } else if (q == '{') {
                let q_pos = i + 1;
                const min_pair = parseUintInPattern(pat, q_pos, end);
                if (min_pair.next > q_pos) {
                    const min_v = min_pair.val;
                    q_pos = min_pair.next;
                    if (q_pos < end && pat[q_pos] == '}') {
                        node.min_rep = min_v;
                        node.max_rep = min_v;
                        i = q_pos + 1;
                        if (i < end && pat[i] == '?') {
                            node.lazy = true;
                            i += 1;
                        }
                    } else if (q_pos < end && pat[q_pos] == ',') {
                        q_pos += 1;
                        if (q_pos < end && pat[q_pos] == '}') {
                            node.min_rep = min_v;
                            node.max_rep = std.math.maxInt(usize);
                            i = q_pos + 1;
                            if (i < end && pat[i] == '?') {
                                node.lazy = true;
                                i += 1;
                            }
                        } else {
                            const max_pair = parseUintInPattern(pat, q_pos, end);
                            if (max_pair.next < end && pat[max_pair.next] == '}') {
                                node.min_rep = min_v;
                                node.max_rep = max_pair.val;
                                i = max_pair.next + 1;
                                if (i < end && pat[i] == '?') {
                                    node.lazy = true;
                                    i += 1;
                                }
                            }
                        }
                    }
                }
            }
        }

        out_nodes[count] = node;
        count += 1;
    }
    return count;
}

/// Backtracking matcher for a parsed node sequence starting at `node_idx` and `text_pos`.
/// Returns the end offset in `text` on success, or `null` on failure.
fn matchNodesFrom(
    pat: string,
    nodes: []const RegexNode,
    node_idx: usize,
    text: string,
    text_pos: usize,
    case_insensitive: bool,
    depth: usize,
): usize? {
    if (depth > 48) return null;
    if (node_idx >= nodes.len) return text_pos;

    const node = nodes[node_idx];

    if (node.kind == .Group) {
        // Match group repetitions
        let positions: [65]usize = [0; 65];
        positions[0] = text_pos;
        let rep_count: usize = 0;

        while (rep_count < node.max_rep && rep_count < 64) {
            if (node.lazy && rep_count >= node.min_rep) {
                if (rest := matchNodesFrom(pat, nodes, node_idx + 1, text, positions[rep_count], case_insensitive, depth + 1)) {
                    return rest;
                }
            }
            if (next_p := matchRegexRange(pat, node.group_start, node.group_end, text, positions[rep_count], case_insensitive, depth + 1)) {
                if (next_p == positions[rep_count] && rep_count >= node.min_rep) {
                    break; // prevent zero-width infinite loop
                }
                rep_count += 1;
                positions[rep_count] = next_p;
            } else {
                break;
            }
        }

        if (rep_count < node.min_rep) return null;

        if (node.lazy) {
            return matchNodesFrom(pat, nodes, node_idx + 1, text, positions[rep_count], case_insensitive, depth + 1);
        }

        // Greedy backtrack from rep_count down to min_rep
        let k = rep_count;
        while (true) {
            if (rest := matchNodesFrom(pat, nodes, node_idx + 1, text, positions[k], case_insensitive, depth + 1)) {
                return rest;
            }
            if (k == node.min_rep) break;
            k -= 1;
        }
        return null;
    }

    // Single-character atom
    let cur_pos = text_pos;
    let rep: usize = 0;
    while (rep < node.max_rep && cur_pos < text.len) {
        if (node.lazy && rep >= node.min_rep) {
            if (rest := matchNodesFrom(pat, nodes, node_idx + 1, text, cur_pos, case_insensitive, depth + 1)) {
                return rest;
            }
        }
        if (!matchSingleAtom(pat, node, text[cur_pos], case_insensitive)) break;
        cur_pos += 1;
        rep += 1;
    }

    if (rep < node.min_rep) return null;

    if (node.lazy) {
        return matchNodesFrom(pat, nodes, node_idx + 1, text, cur_pos, case_insensitive, depth + 1);
    }

    // Greedy backtrack
    let k = rep;
    while (true) {
        const try_pos = text_pos + k;
        if (rest := matchNodesFrom(pat, nodes, node_idx + 1, text, try_pos, case_insensitive, depth + 1)) {
            return rest;
        }
        if (k == node.min_rep) break;
        k -= 1;
    }
    return null;
}

/// Matches a regex pattern slice `pat[p_start..p_end]` (handling top-level `|` alternations)
/// anchored at `text[text_pos]`. Returns end offset on match or null.
fn matchRegexRange(
    pat: string,
    p_start: usize,
    p_end: usize,
    text: string,
    text_pos: usize,
    case_insensitive: bool,
    depth: usize,
): usize? {
    if (depth > 48) return null;

    // Split top-level alternatives separated by `|`
    let alt_start = p_start;
    let i = p_start;
    let paren_depth: usize = 0;
    let in_class = false;

    while (i <= p_end) : (i += 1) {
        let is_split = false;
        if (i == p_end) {
            is_split = true;
        } else if (pat[i] == '\\') {
            i += 1;
            continue;
        } else if (in_class) {
            if (pat[i] == ']') in_class = false;
        } else if (pat[i] == '[') {
            in_class = true;
        } else if (pat[i] == '(') {
            paren_depth += 1;
        } else if (pat[i] == ')') {
            if (paren_depth > 0) paren_depth -= 1;
        } else if (pat[i] == '|' && paren_depth == 0) {
            is_split = true;
        }

        if (is_split) {
            let nodes: [64]RegexNode = undefined;
            const node_count = parseRegexSequence(pat, alt_start, i, *nodes);
            if (end_pos := matchNodesFrom(pat, nodes[0..node_count], 0, text, text_pos, case_insensitive, depth + 1)) {
                return end_pos;
            }
            alt_start = i + 1;
        }
    }
    return null;
}

/// Public anchored regex matcher: tries to match `pattern` at `text[offset]`.
/// Returns matched byte length or `null`.
pub fn matchRegexAt(pattern: string, text: string, offset: usize, case_insensitive: bool): usize? {
    if (pattern.len == 0) return 0;
    if (end_pos := matchRegexRange(pattern, 0, pattern.len, text, offset, case_insensitive, 0)) {
        if (end_pos >= offset) return end_pos - offset;
    }
    return null;
}

/// Executes any `TokenPattern` at `text[offset]`, returning matched byte length (> 0) or `null`.
pub fn matchTokenPatternAt(
    pattern: TokenPattern,
    text: string,
    offset: usize,
    matched_tokens: []const IToken,
): usize? {
    if (offset >= text.len) return null;
    switch (pattern.kind) {
        .NA => return null,
        .Literal => {
            if (matchesLiteralAt(text, offset, pattern.literal, pattern.case_insensitive)) {
                return pattern.literal.len;
            }
            return null;
        },
        .CharClass => {
            return matchBuiltinCharClass(pattern.char_class, text, offset);
        },
        .Regex => {
            if (len := matchRegexAt(pattern.regex_source, text, offset, pattern.case_insensitive)) {
                return if (len > 0) len else null;
            }
            return null;
        },
        .Custom => {
            if (f := pattern.custom_fn) {
                if (len := f(text, offset)) {
                    return if (len > 0) len else null;
                }
            }
            return null;
        },
        .CustomWithContext => {
            if (f := pattern.custom_ctx_fn) {
                if (len := f(text, offset, matched_tokens)) {
                    return if (len > 0) len else null;
                }
            }
            return null;
        },
    }
}

// ============================================================================
// Start-Character Optimization Analysis
// ============================================================================

/// Determines whether a TokenPattern can start with a specific ASCII byte `ch`,
/// or sets `unbounded` to true if any start character is possible.
fn collectStartCharsForPattern(
    tok: TokenType,
    table: *[256]bool,
): bool {
    // Use explicit start_chars_hint if provided
    if (tok.start_chars_len > 0) {
        let i: usize = 0;
        while (i < tok.start_chars_len) : (i += 1) {
            table[tok.start_chars_buf[i]] = true;
        }
        return true;
    }

    const pat = tok.PATTERN;
    switch (pat.kind) {
        .NA => return true, // matches nothing
        .Literal => {
            if (pat.literal.len == 0) return false;
            const c0 = pat.literal[0];
            if (pat.case_insensitive && isAlpha(c0)) {
                table[asciiLower(c0)] = true;
                table[asciiLower(c0) - 32] = true;
            } else {
                table[c0] = true;
            }
            return true;
        },
        .CharClass => {
            switch (pat.char_class) {
                .None => return true,
                .Whitespace => {
                    table[' '] = true;
                    table['\t'] = true;
                    table['\n'] = true;
                    table['\r'] = true;
                    table[0x0B] = true;
                    table[0x0C] = true;
                    return true;
                },
                .HorizontalWhitespace => {
                    table[' '] = true;
                    table['\t'] = true;
                    return true;
                },
                .LineBreak => {
                    table['\n'] = true;
                    table['\r'] = true;
                    return true;
                },
                .Digits => {
                    let c: usize = '0';
                    while (c <= '9') : (c += 1) table[c] = true;
                    return true;
                },
                .Integer => {
                    table['-'] = true;
                    let c: usize = '0';
                    while (c <= '9') : (c += 1) table[c] = true;
                    return true;
                },
                .Number => {
                    table['-'] = true;
                    let c: usize = '0';
                    while (c <= '9') : (c += 1) table[c] = true;
                    return true;
                },
                .Identifier => {
                    table['_'] = true;
                    table['$'] = true;
                    let c: usize = 'a';
                    while (c <= 'z') : (c += 1) table[c] = true;
                    let u: usize = 'A';
                    while (u <= 'Z') : (u += 1) table[u] = true;
                    return true;
                },
                .Alpha => {
                    let c: usize = 'a';
                    while (c <= 'z') : (c += 1) table[c] = true;
                    let u: usize = 'A';
                    while (u <= 'Z') : (u += 1) table[u] = true;
                    return true;
                },
                .HexNumber => {
                    table['0'] = true;
                    return true;
                },
                .DoubleQuotedString => {
                    table['"'] = true;
                    return true;
                },
                .SingleQuotedString => {
                    table['\''] = true;
                    return true;
                },
                .LineCommentSlash => {
                    table['/'] = true;
                    return true;
                },
                .BlockCommentSlashStar => {
                    table['/'] = true;
                    return true;
                },
            }
        },
        .Regex => {
            // Conservative start-char extraction for simple leading atoms without top-level `|`
            const src = pat.regex_source;
            if (src.len == 0) return false;
            // Check if there is a top-level `|`
            let has_alt = false;
            let pd: usize = 0;
            let ic = false;
            let k: usize = 0;
            while (k < src.len) : (k += 1) {
                if (src[k] == '\\') {
                    k += 1;
                    continue;
                }
                if (ic) {
                    if (src[k] == ']') ic = false;
                } else if (src[k] == '[') {
                    ic = true;
                } else if (src[k] == '(') {
                    pd += 1;
                } else if (src[k] == ')') {
                    if (pd > 0) pd -= 1;
                } else if (src[k] == '|' && pd == 0) {
                    has_alt = true;
                    break;
                }
            }
            if (has_alt) return false;

            // Check if first atom is optional (`?` or `*` or `{0,...}`)
            let nodes: [64]RegexNode = undefined;
            const ncnt = parseRegexSequence(src, 0, src.len, *nodes);
            if (ncnt == 0) return false;
            if (nodes[0].min_rep == 0) return false;

            if (nodes[0].kind == .Group) return false;
            if (nodes[0].kind == .AnyChar) return false;

            let byte_val: usize = 0;
            while (byte_val < 128) : (byte_val += 1) {
                if (matchSingleAtom(src, nodes[0], @as(u8, @intCast(byte_val)), pat.case_insensitive)) {
                    table[byte_val] = true;
                }
            }
            return true;
        },
        .Custom => return false,
        .CustomWithContext => return false,
    }
}

/// Checks if a pattern may match line terminators (`\n` or `\r`).
fn patternCanMatchLineBreaks(tok: TokenType): bool {
    if (tok.LINE_BREAKS == .True) return true;
    if (tok.LINE_BREAKS == .False) return false;
    switch (tok.PATTERN.kind) {
        .NA => return false,
        .Literal => {
            for (c of tok.PATTERN.literal) {
                if (c == '\n' || c == '\r') return true;
            }
            return false;
        },
        .CharClass => {
            return switch (tok.PATTERN.char_class) {
                .Whitespace => true,
                .LineBreak => true,
                .BlockCommentSlashStar => true,
                .DoubleQuotedString => true,
                .SingleQuotedString => true,
                else => false,
            };
        },
        .Regex => return true, // conservative default
        .Custom => return true,
        .CustomWithContext => return true,
    }
}

// ============================================================================
// Compiled Mode State & Lexer
// ============================================================================

/// Pre-compiled per-mode dispatch tables for O(1) first-char filtering.
struct CompiledLexerMode {
    name: string = "",
    tokens: std.ArrayListUnmanaged(TokenType) = .empty,
    /// For each ASCII byte 0..127, indices into `tokens` that may match starting with that byte.
    char_buckets: [128]std.ArrayListUnmanaged(usize) = undefined,
    /// Fallback list of token indices for non-ASCII bytes (>= 128).
    fallback_indices: std.ArrayListUnmanaged(usize) = .empty,
    /// Whether each token can contain line breaks.
    can_have_line_breaks: std.ArrayListUnmanaged(bool) = .empty,

    static fn init(allocator: std.mem.Allocator, mode_name: string, mode_tokens: []const TokenType): CompiledLexerMode! {
        let mode = CompiledLexerMode{
            name: mode_name,
            tokens: .empty,
            fallback_indices: .empty,
            can_have_line_breaks: .empty,
        };
        let b: usize = 0;
        while (b < 128) : (b += 1) {
            mode.char_buckets[b] = .empty;
        }

        for (tok of mode_tokens) {
            if (tok.PATTERN.isNA()) continue; // abstract category tokens are not lexed
            const tok_pos = mode.tokens.items.len;
            try mode.tokens.append(allocator, tok);
            try mode.can_have_line_breaks.append(allocator, patternCanMatchLineBreaks(tok));

            let start_map: [256]bool = [false; 256];
            const bounded = collectStartCharsForPattern(tok, *start_map);
            if (bounded) {
                let c: usize = 0;
                while (c < 128) : (c += 1) {
                    if (start_map[c]) {
                        try mode.char_buckets[c].append(allocator, tok_pos);
                    }
                }
                // Also add to fallback if any high byte or custom char class
                let has_high = false;
                let h: usize = 128;
                while (h < 256) : (h += 1) {
                    if (start_map[h]) {
                        has_high = true;
                        break;
                    }
                }
                if (has_high) {
                    try mode.fallback_indices.append(allocator, tok_pos);
                }
            } else {
                // Unbounded pattern: register in all 128 ASCII buckets and fallback
                let c: usize = 0;
                while (c < 128) : (c += 1) {
                    try mode.char_buckets[c].append(allocator, tok_pos);
                }
                try mode.fallback_indices.append(allocator, tok_pos);
            }
        }

        return mode;
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.tokens.deinit(allocator);
        let b: usize = 0;
        while (b < 128) : (b += 1) {
            _.char_buckets[b].deinit(allocator);
        }
        _.fallback_indices.deinit(allocator);
        _.can_have_line_breaks.deinit(allocator);
    }

    /// Finds a token index in this mode by `tokenTypeIdx`.
    fn findTokenPosByIdx(tok_idx: u32): usize? {
        let i: usize = 0;
        while (i < _.tokens.items.len) : (i += 1) {
            if (_.tokens.items[i].tokenTypeIdx == tok_idx) return i;
        }
        return null;
    }
}

/// Validates a single-mode or multi-mode lexer definition.
pub fn validateLexerDefinition(
    allocator: std.mem.Allocator,
    modes: []const LexerModeDefinition,
    default_mode: string,
    is_multi_mode: bool,
): ([]ILexerDefinitionError)! {
    let errs: std.ArrayListUnmanaged(ILexerDefinitionError) = .empty;
    errdefer errs.deinit(allocator);

    if (is_multi_mode) {
        if (default_mode.len == 0) {
            try errs.append(allocator, ILexerDefinitionError{
                message: "A Multi Mode Lexer cannot be initialized without a <defaultMode> property in its definition",
                err_type: .MULTI_MODE_LEXER_WITHOUT_DEFAULT_MODE,
            });
        } else {
            let found_default = false;
            for (m of modes) {
                if (strEq(m.name, default_mode)) {
                    found_default = true;
                    break;
                }
            }
            if (!found_default) {
                try errs.append(allocator, ILexerDefinitionError{
                    message: "A Multi Mode Lexer cannot be initialized with a <defaultMode> that does not exist in <modes>",
                    err_type: .MULTI_MODE_LEXER_DEFAULT_MODE_VALUE_DOES_NOT_EXIST,
                });
            }
        }
    }

    for (m of modes) {
        for (tok of m.tokens) {
            if (tok.name.len == 0) {
                try errs.append(allocator, ILexerDefinitionError{
                    message: "TokenType in Lexer definition is missing a name",
                    err_type: .LEXER_DEFINITION_CANNOT_CONTAIN_UNDEFINED,
                });
            }
            // Validate push_mode target exists
            if (tok.PUSH_MODE.len > 0) {
                let target_found = false;
                for (target_m of modes) {
                    if (strEq(target_m.name, tok.PUSH_MODE)) {
                        target_found = true;
                        break;
                    }
                }
                if (!target_found) {
                    try errs.append(allocator, ILexerDefinitionError{
                        message: "TokenType push_mode references a mode that does not exist",
                        err_type: .PUSH_MODE_DOES_NOT_EXIST,
                        token_type_name: tok.name,
                    });
                }
            }
            // Check for empty literal pattern
            if (tok.PATTERN.kind == .Literal && tok.PATTERN.literal.len == 0) {
                try errs.append(allocator, ILexerDefinitionError{
                    message: "TokenType has an empty literal pattern",
                    err_type: .EMPTY_MATCH_PATTERN,
                    token_type_name: tok.name,
                });
            }
        }
    }

    return try errs.toOwnedSlice(allocator);
}

/// Core Chevrotain Lexer supporting single-mode and multi-mode tokenization,
/// start-char optimization, `LONGER_ALT`, `SKIPPED`, named groups, `push_mode`/`pop_mode`,
/// and exact line/column/offset tracking.
pub struct Lexer {
    allocator: std.mem.Allocator,
    config: ILexerConfig = DEFAULT_LEXER_CONFIG,
    is_multi_mode: bool = false,
    default_mode_idx: usize = 0,
    modes: std.ArrayListUnmanaged(CompiledLexerMode) = .empty,
    lexerDefinitionErrors: std.ArrayListUnmanaged(ILexerDefinitionError) = .empty,

    /// Static sentinel constants matching upstream `Lexer.SKIPPED` and `Lexer.NA`.
    static {
        const SKIPPED: string = LEXER_SKIPPED;
        const NA: TokenPattern = TokenPattern.na();
    }

    /// Initializes a single-mode Lexer from a slice of TokenTypes.
    static fn init(
        allocator: std.mem.Allocator,
        token_types: []const TokenType,
        config: ILexerConfig,
    ): Lexer! {
        let single_modes: [1]LexerModeDefinition = [
            LexerModeDefinition{ name: "default", tokens: token_types },
        ];
        return try Lexer.initInternal(allocator, single_modes[0..1], "default", false, config);
    }

    /// Initializes a multi-mode Lexer from a `MultiModeLexerDefinition`.
    static fn initMultiMode(
        allocator: std.mem.Allocator,
        def: MultiModeLexerDefinition,
        config: ILexerConfig,
    ): Lexer! {
        return try Lexer.initInternal(allocator, def.modes, def.defaultMode, true, config);
    }

    static fn initInternal(
        allocator: std.mem.Allocator,
        mode_defs: []const LexerModeDefinition,
        default_mode_name: string,
        is_multi_mode: bool,
        config: ILexerConfig,
    ): Lexer! {
        let lex = Lexer{
            allocator: allocator,
            config: config,
            is_multi_mode: is_multi_mode,
            default_mode_idx: 0,
            modes: .empty,
            lexerDefinitionErrors: .empty,
        };

        if (!config.skipValidations) {
            const val_errs = try validateLexerDefinition(allocator, mode_defs, default_mode_name, is_multi_mode);
            defer { unsafe { allocator.free(val_errs); } }
            for (e of val_errs) {
                try lex.lexerDefinitionErrors.append(allocator, e);
            }
        }

        let idx: usize = 0;
        for (m of mode_defs) {
            const compiled = try CompiledLexerMode.init(allocator, m.name, m.tokens);
            try lex.modes.append(allocator, compiled);
            if (strEq(m.name, default_mode_name)) {
                lex.default_mode_idx = idx;
            }
            idx += 1;
        }

        return lex;
    }

    fn deinit(*_) {
        for (*m of _.modes.items) {
            m.deinit(_.allocator);
        }
        _.modes.deinit(_.allocator);
        _.lexerDefinitionErrors.deinit(_.allocator);
    }

    /// Looks up a mode index by name.
    fn findModeIndex(mode_name: string): usize? {
        let i: usize = 0;
        while (i < _.modes.items.len) : (i += 1) {
            if (strEq(_.modes.items[i].name, mode_name)) return i;
        }
        return null;
    }

    /// Tokenizes `text` starting in the default mode (or `initial_mode` if non-empty).
    fn tokenize(text: string): ILexingResult! {
        return try _.tokenizeWithMode(text, "");
    }

    /// Tokenizes `text` starting in a specific named mode (or default mode when empty).
    fn tokenizeWithMode(text: string, initial_mode: string): ILexingResult! {
        let result = ILexingResult.init(_.allocator);
        errdefer result.deinit();

        if (_.modes.items.len == 0) return result;

        let start_mode_idx = _.default_mode_idx;
        if (initial_mode.len > 0) {
            if (found := _.findModeIndex(initial_mode)) {
                start_mode_idx = found;
            }
        }

        let mode_stack: [64]usize = [0; 64];
        mode_stack[0] = start_mode_idx;
        let mode_depth: usize = 1;

        let offset: usize = 0;
        let line: usize = 1;
        let column: usize = 1;
        const n = text.len;
        const track_full = _.config.positionTracking == .full;
        const track_start = _.config.positionTracking == .onlyStart || track_full;

        let unrec_start_offset: usize = INVALID_OFFSET;
        let unrec_start_line: usize = 0;
        let unrec_start_col: usize = 0;

        while (offset < n) {
            const curr_mode_idx = mode_stack[mode_depth - 1];
            const curr_mode = _.modes.items[curr_mode_idx];
            const ch = text[offset];

            const candidates: []const usize = if (ch < 128)
                curr_mode.char_buckets[ch].items
            else
                curr_mode.fallback_indices.items;

            let matched_pos: usize? = null;
            let matched_len: usize = 0;

            // Try candidate tokens in definition order (first match wins, unless LONGER_ALT beats it)
            for (cand_idx of candidates) {
                const tok_type = curr_mode.tokens.items[cand_idx];
                if (mlen := matchTokenPatternAt(tok_type.PATTERN, text, offset, result.tokens.items)) {
                    if (mlen > 0) {
                        matched_pos = cand_idx;
                        matched_len = mlen;

                        // Check LONGER_ALT candidates if any are configured
                        if (tok_type.longer_alt_len > 0) {
                            let la_i: usize = 0;
                            while (la_i < tok_type.longer_alt_len) : (la_i += 1) {
                                const alt_type_idx = tok_type.longer_alt_buf[la_i];
                                if (alt_pos := curr_mode.findTokenPosByIdx(alt_type_idx)) {
                                    const alt_tok = curr_mode.tokens.items[alt_pos];
                                    if (alt_len := matchTokenPatternAt(alt_tok.PATTERN, text, offset, result.tokens.items)) {
                                        if (alt_len > matched_len) {
                                            matched_pos = alt_pos;
                                            matched_len = alt_len;
                                        }
                                    }
                                }
                            }
                        }
                        break;
                    }
                }
            }

            if (mpos := matched_pos) {
                // Flush any accumulated unrecognized characters as a single ILexingError
                if (unrec_start_offset != INVALID_OFFSET) {
                    const err_len = offset - unrec_start_offset;
                    const err_msg = try DefaultLexerErrorProvider.buildUnexpectedCharactersMessage(
                        _.allocator,
                        text,
                        unrec_start_offset,
                        err_len,
                        if (track_start) unrec_start_line else 0,
                        if (track_start) unrec_start_col else 0,
                    );
                    try result.owned_messages.append(_.allocator, err_msg);
                    try result.errors.append(_.allocator, ILexingError{
                        offset: unrec_start_offset,
                        line: if (track_start) unrec_start_line else 0,
                        column: if (track_start) unrec_start_col else 0,
                        length: err_len,
                        message: err_msg,
                    });
                    unrec_start_offset = INVALID_OFFSET;
                }

                const tok_type = curr_mode.tokens.items[mpos];
                const image = text[offset .. offset + matched_len];
                const start_offset = offset;
                const end_offset = offset + matched_len - 1;
                const start_line = if (track_start) line else 0;
                const start_col = if (track_start) column else 0;

                // Advance line/column tracking
                let end_line: usize = 0;
                let end_col: usize = 0;
                if (track_start) {
                    if (curr_mode.can_have_line_breaks.items[mpos]) {
                        let k: usize = 0;
                        while (k < matched_len) : (k += 1) {
                            const bc = image[k];
                            if (bc == '\n') {
                                line += 1;
                                column = 1;
                            } else if (bc == '\r') {
                                if (k + 1 < matched_len && image[k + 1] == '\n') {
                                    k += 1;
                                }
                                line += 1;
                                column = 1;
                            } else {
                                column += 1;
                            }
                        }
                        if (track_full) {
                            end_line = line;
                            end_col = if (column > 1) column - 1 else 1;
                        }
                    } else {
                        column += matched_len;
                        if (track_full) {
                            end_line = start_line;
                            end_col = start_col + matched_len - 1;
                        }
                    }
                }

                offset += matched_len;

                const token = createTokenInstance(
                    tok_type,
                    image,
                    start_offset,
                    end_offset,
                    start_line,
                    end_line,
                    start_col,
                    end_col,
                );

                // Route token to skipped / custom group / main tokens output
                if (tok_type.isSkipped()) {
                    // Intentionally discarded
                } else if (tok_type.hasCustomGroup()) {
                    try result.appendToGroup(tok_type.GROUP, token);
                } else {
                    try result.tokens.append(_.allocator, token);
                }

                // Handle multi-mode transitions (pop_mode before push_mode, matching Chevrotain)
                if (tok_type.POP_MODE) {
                    if (mode_depth > 1) {
                        mode_depth -= 1;
                    } else {
                        const pop_msg = try DefaultLexerErrorProvider.buildUnableToPopLexerModeMessage(
                            _.allocator,
                            token,
                        );
                        try result.owned_messages.append(_.allocator, pop_msg);
                        try result.errors.append(_.allocator, ILexingError{
                            offset: start_offset,
                            line: start_line,
                            column: start_col,
                            length: matched_len,
                            message: pop_msg,
                        });
                    }
                }
                if (tok_type.PUSH_MODE.len > 0) {
                    if (next_mode := _.findModeIndex(tok_type.PUSH_MODE)) {
                        if (mode_depth < 64) {
                            mode_stack[mode_depth] = next_mode;
                            mode_depth += 1;
                        }
                    }
                }
            } else {
                // Unrecognized character: enter error recovery if enabled
                if (unrec_start_offset == INVALID_OFFSET) {
                    unrec_start_offset = offset;
                    unrec_start_line = line;
                    unrec_start_col = column;
                }

                if (ch == '\n') {
                    line += 1;
                    column = 1;
                } else if (ch == '\r') {
                    if (offset + 1 < n && text[offset + 1] == '\n') {
                        offset += 1;
                    }
                    line += 1;
                    column = 1;
                } else {
                    column += 1;
                }
                offset += 1;

                if (!_.config.recoveryEnabled) {
                    break;
                }
            }
        }

        // Flush trailing unrecognized characters if any
        if (unrec_start_offset != INVALID_OFFSET) {
            const err_len = offset - unrec_start_offset;
            const err_msg = try DefaultLexerErrorProvider.buildUnexpectedCharactersMessage(
                _.allocator,
                text,
                unrec_start_offset,
                err_len,
                if (track_start) unrec_start_line else 0,
                if (track_start) unrec_start_col else 0,
            );
            try result.owned_messages.append(_.allocator, err_msg);
            try result.errors.append(_.allocator, ILexingError{
                offset: unrec_start_offset,
                line: if (track_start) unrec_start_line else 0,
                column: if (track_start) unrec_start_col else 0,
                length: err_len,
                message: err_msg,
            });
        }

        return result;
    }
}
