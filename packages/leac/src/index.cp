// Source: npm/leac@0.7.0 (https://github.com/mxxii/leac.git, MIT) | Upstream LOC: 131 -> CP LOC: 670 (511.5%)
// Pure CP 1:1 port of leac (lib/leac.mjs + lib/leac.d.mts): composable sticky lexer / tokenizer.

const std = @import("std");

/// Error set returned by `leac` rule validation and lexing.
pub const LeacError = error{
    /// Rule has an empty `name`, which is not allowed.
    EmptyRuleName,
    /// `StringRule` has an empty `str`, which is not allowed.
    EmptyStringRule,
    /// `RegexRule` contains the global flag (`g`), which is not allowed.
    GlobalFlagNotAllowed,
    /// Invalid regex pattern syntax.
    InvalidPattern,
};

/// Options for a `Lexer`.
pub struct Options {
    /// Enable 1-based line and column number computation on emitted tokens.
    line_numbers: bool = false,
}

/// 1-based source position computed by `PositionQuery`.
pub struct Position {
    line: usize,
    column: usize,
}

/// Incremental line/column resolver mirroring `createPositionQuery` in upstream `leac`.
pub struct PositionQuery {
    allocator: std.mem.Allocator,
    offsets: std.ArrayList(i64),
    line_index: usize,

    /// Precompute newline byte offsets for `str` (with `-1` sentinel at index 0).
    pub static fn init(allocator: std.mem.Allocator, str: []const u8): anyerror!PositionQuery {
        let offsets: std.ArrayList(i64) = .empty;
        errdefer offsets.deinit(allocator);
        try offsets.append(allocator, -1);

        let idx: usize = 0;
        while (idx < str.len) {
            if (str[idx] == '\n') {
                try offsets.append(allocator, @as(i64, @intCast(idx)));
            }
            idx += 1;
        }

        return PositionQuery{
            allocator: allocator,
            offsets: offsets,
            line_index: 1,
        };
    }

    /// Free the precomputed offset table.
    pub fn deinit(*_) {
        _.offsets.deinit(_.allocator);
    }

    /// Query the 1-based `(line, column)` for byte `offset`.
    pub fn query(*_, offset: usize): Position {
        const off_i64 = @as(i64, @intCast(offset));
        while (_.line_index > 1 && off_i64 < _.offsets.items[_.line_index - 1]) {
            _.line_index -= 1;
        }
        while (_.line_index < _.offsets.items.len && off_i64 > _.offsets.items[_.line_index]) {
            _.line_index += 1;
        }
        const col = @as(usize, @intCast(off_i64 - _.offsets.items[_.line_index - 1]));
        return Position{
            line: _.line_index,
            column: col,
        };
    }
}

/// Token object produced by matching an individual lexing rule.
pub struct Token {
    /// Name of the `Lexer` state containing the rule that produced this token.
    state: []const u8,
    /// Name of the `Rule` that produced this token.
    name: []const u8,
    /// Text matched by the rule (or replaced text for `ReplacementRule`).
    text: []const u8,
    /// Whether `text` was heap-allocated by a replacement rule and must be freed on `deinit`.
    text_owned: bool,
    /// Start byte index of the match in the input string.
    offset: usize,
    /// Length of the matched substring in the input (before replacement).
    len: usize,
    /// 1-based line number (0 when `options.line_numbers` is `false`).
    line: usize,
    /// 1-based column number (0 when `options.line_numbers` is `false`).
    column: usize,
}

/// Result returned by `Lexer.lex`.
pub struct LexerResult {
    allocator: std.mem.Allocator,
    /// Array of emitted tokens.
    tokens: std.ArrayList(Token),
    /// Final byte offset where lexing stopped.
    offset: usize,
    /// `true` if the entire input string was tokenized (`input.len <= offset`).
    complete: bool,

    /// Free the token list and any heap-owned replacement token texts.
    pub fn deinit(*_) {
        for (tok of _.tokens.items) {
            if (tok.text_owned) {
                _.allocator.free(tok.text);
            }
        }
        _.tokens.deinit(_.allocator);
    }
}

/// Custom sticky matcher function: receives `(input, offset)` and returns matched byte length (`0` = no match).
pub type CustomMatcherFn = *const fn ([]const u8, usize): usize;

/// Custom replacement function: receives `(allocator, matched_text)` and returns newly allocated replacement text.
pub type ReplacerFn = *const fn (std.mem.Allocator, []const u8): anyerror![]u8;

/// Matching strategy for a lexing rule.
pub union(enum) RuleKind {
    /// Base `Rule`: exact literal match against `rule.name`.
    exact_name,
    /// `StringRule`: exact literal match against `str`.
    exact_str: []const u8,
    /// `RegexRule` / `ReplacementRule`: sticky pattern match.
    regex: []const u8,
    /// Custom sticky matcher callback.
    custom: CustomMatcherFn,
}

/// Lexing rule definition covering upstream `Rule`, `StringRule`, `RegexRule`, and `ReplacementRule`.
pub struct Rule {
    /// Name of the rule (and of tokens emitted by this rule).
    name: []const u8,
    /// Rule matching strategy.
    kind: RuleKind = RuleKind.exact_name,
    /// Optional regex flags (e.g. `"i"` for case-insensitive; `"g"` is rejected).
    flags: []const u8 = "",
    /// If `true`, matched tokens are consumed without being emitted.
    discard: bool = false,
    /// Optional child `Lexer` to push after this rule matches.
    push: (*const Lexer)? = null,
    /// If `true`, stop lexing after this rule matches and return to caller / parent lexer.
    pop: bool = false,
    /// Optional replacement template string (`$&` inserts matched text, `$$` inserts `$`).
    replace_str: ([]const u8)? = null,
    /// Optional custom replacement callback.
    replace_fn: ReplacerFn? = null,

    /// Create a base `Rule` matching `name` literally.
    pub static fn literal(name: []const u8): Rule {
        return Rule{
            name: name,
            kind: RuleKind.exact_name,
        };
    }

    /// Create a `StringRule` matching exact literal `str` under token name `name`.
    pub static fn string(name: []const u8, str: []const u8): Rule {
        return Rule{
            name: name,
            kind: RuleKind{ exact_str: str },
        };
    }

    /// Create a `RegexRule` matching sticky `pattern` with optional `flags`.
    pub static fn regex(name: []const u8, pattern: []const u8, flags: []const u8): Rule {
        return Rule{
            name: name,
            kind: RuleKind{ regex: pattern },
            flags: flags,
        };
    }

    /// Create a `ReplacementRule` matching sticky `pattern` and replacing output token text.
    pub static fn replacement(name: []const u8, pattern: []const u8, flags: []const u8, replace_str: []const u8): Rule {
        return Rule{
            name: name,
            kind: RuleKind{ regex: pattern },
            flags: flags,
            replace_str: replace_str,
        };
    }

    /// Create a rule backed by a custom sticky matcher callback.
    pub static fn custom(name: []const u8, matcher: CustomMatcherFn): Rule {
        return Rule{
            name: name,
            kind: RuleKind{ custom: matcher },
        };
    }
}

/// Escape regex metacharacters in `str` (mirrors `escapeRegExp` in upstream `leac`).
pub fn escapeRegExp(allocator: std.mem.Allocator, str: []const u8): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    for (ch of str) {
        const is_special = ch == '-' || ch == '[' || ch == ']' || ch == '{' || ch == '}' ||
            ch == '(' || ch == ')' || ch == '*' || ch == '+' || ch == '!' || ch == '<' ||
            ch == '=' || ch == ':' || ch == '?' || ch == '.' || ch == '/' || ch == '\\' ||
            ch == '^' || ch == '$' || ch == '|' || ch == '#' || ch == ',' ||
            ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\x0c';
        if (is_special) {
            try out.append(allocator, '\\');
        }
        try out.append(allocator, ch);
    }

    return out.toOwnedSlice(allocator);
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn eqChar(a: u8, b: u8, ci: bool): bool {
    if (ci) {
        return toLowerAscii(a) == toLowerAscii(b);
    }
    return a == b;
}

fn isSpaceChar(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\x0c' || c == '\x0b';
}

fn isWordChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

fn isDigitChar(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn matchEscapeClass(esc: u8, c: u8, ci: bool): bool {
    return switch (esc) {
        'd' => isDigitChar(c),
        'D' => !isDigitChar(c),
        'w' => isWordChar(c),
        'W' => !isWordChar(c),
        's' => isSpaceChar(c),
        'S' => !isSpaceChar(c),
        'n' => c == '\n',
        'r' => c == '\r',
        't' => c == '\t',
        'f' => c == '\x0c',
        else => eqChar(esc, c, ci),
    };
}

/// Match a single atom starting at `pat[pidx]` against `input[pos]`.
/// Returns `next_pidx` (past the atom) if matched, or `null` if no match.
fn matchSingleAtom(pat: []const u8, pidx: usize, ch: u8, ci: bool): usize? {
    if (pidx >= pat.len) {
        return null;
    }
    const p = pat[pidx];
    if (p == '.') {
        if (ch != '\n' && ch != '\r') {
            return pidx + 1;
        }
        return null;
    }
    if (p == '\\') {
        if (pidx + 1 >= pat.len) {
            return null;
        }
        if (matchEscapeClass(pat[pidx + 1], ch, ci)) {
            return pidx + 2;
        }
        return null;
    }
    if (p == '[') {
        let j = pidx + 1;
        let negated = false;
        if (j < pat.len && pat[j] == '^') {
            negated = true;
            j += 1;
        }
        let matched = false;
        let first = true;
        while (j < pat.len && (first || pat[j] != ']')) {
            first = false;
            if (pat[j] == '\\' && j + 1 < pat.len) {
                if (matchEscapeClass(pat[j + 1], ch, ci)) {
                    matched = true;
                }
                j += 2;
            } else if (j + 2 < pat.len && pat[j + 1] == '-' && pat[j + 2] != ']') {
                const lo = pat[j];
                const hi = pat[j + 2];
                if (ci) {
                    const cl = toLowerAscii(ch);
                    if (cl >= toLowerAscii(lo) && cl <= toLowerAscii(hi)) {
                        matched = true;
                    }
                } else if (ch >= lo && ch <= hi) {
                    matched = true;
                }
                j += 3;
            } else {
                if (eqChar(pat[j], ch, ci)) {
                    matched = true;
                }
                j += 1;
            }
        }
        if (j < pat.len && pat[j] == ']') {
            const ok = if (negated) !matched else matched;
            if (ok) {
                return j + 1;
            }
        }
        return null;
    }
    if (eqChar(p, ch, ci)) {
        return pidx + 1;
    }
    return null;
}

/// Find the end index of an atom starting at `pat[pidx]`.
fn atomEnd(pat: []const u8, pidx: usize): usize {
    if (pidx >= pat.len) {
        return pidx;
    }
    if (pat[pidx] == '\\') {
        return if (pidx + 2 <= pat.len) pidx + 2 else pat.len;
    }
    if (pat[pidx] == '[') {
        let j = pidx + 1;
        if (j < pat.len && pat[j] == '^') {
            j += 1;
        }
        let first = true;
        while (j < pat.len && (first || pat[j] != ']')) {
            first = false;
            if (pat[j] == '\\' && j + 1 < pat.len) {
                j += 2;
            } else {
                j += 1;
            }
        }
        return if (j < pat.len) j + 1 else pat.len;
    }
    return pidx + 1;
}

/// Parse an optional quantifier (`*`, `+`, `?`, `{n}`, `{n,}`, `{n,m}`) at `pat[qidx]`.
struct Quant {
    min_rep: usize,
    max_rep: usize,
    next_pidx: usize,
}

fn parseQuantifier(pat: []const u8, qidx: usize): Quant {
    if (qidx >= pat.len) {
        return Quant{ min_rep: 1, max_rep: 1, next_pidx: qidx };
    }
    const c = pat[qidx];
    if (c == '*') {
        return Quant{ min_rep: 0, max_rep: 1000000, next_pidx: qidx + 1 };
    }
    if (c == '+') {
        return Quant{ min_rep: 1, max_rep: 1000000, next_pidx: qidx + 1 };
    }
    if (c == '?') {
        return Quant{ min_rep: 0, max_rep: 1, next_pidx: qidx + 1 };
    }
    if (c == '{') {
        let j = qidx + 1;
        let min_v: usize = 0;
        let has_min = false;
        while (j < pat.len && isDigitChar(pat[j])) {
            min_v = min_v * 10 + @as(usize, pat[j] - '0');
            has_min = true;
            j += 1;
        }
        if (has_min && j < pat.len && pat[j] == '}') {
            return Quant{ min_rep: min_v, max_rep: min_v, next_pidx: j + 1 };
        }
        if (has_min && j < pat.len && pat[j] == ',') {
            j += 1;
            if (j < pat.len && pat[j] == '}') {
                return Quant{ min_rep: min_v, max_rep: 1000000, next_pidx: j + 1 };
            }
            let max_v: usize = 0;
            let has_max = false;
            while (j < pat.len && isDigitChar(pat[j])) {
                max_v = max_v * 10 + @as(usize, pat[j] - '0');
                has_max = true;
                j += 1;
            }
            if (has_max && j < pat.len && pat[j] == '}') {
                return Quant{ min_rep: min_v, max_rep: max_v, next_pidx: j + 1 };
            }
        }
    }
    return Quant{ min_rep: 1, max_rep: 1, next_pidx: qidx };
}

fn matchSeq(pat: []const u8, pidx: usize, input: []const u8, pos: usize, ci: bool): usize? {
    if (pidx >= pat.len) {
        return pos;
    }
    const a_end = atomEnd(pat, pidx);
    const q = parseQuantifier(pat, a_end);

    // Greedily match as many repetitions as possible up to q.max_rep
    let count: usize = 0;
    let cur = pos;
    while (count < q.max_rep && cur < input.len) {
        if (matchSingleAtom(pat, pidx, input[cur], ci) != null) {
            cur += 1;
            count += 1;
        } else {
            break;
        }
    }

    // Backtrack from `count` down to `q.min_rep`
    let try_count = count;
    while (true) {
        if (try_count < q.min_rep) {
            return null;
        }
        if (res := matchSeq(pat, q.next_pidx, input, pos + try_count, ci)) {
            return res;
        }
        if (try_count == 0) {
            return null;
        }
        try_count -= 1;
    }
}

/// Sticky pattern match supporting top-level `|` alternation, character classes, escapes, and quantifiers.
/// Returns the matched byte length at `input[offset..]`, or `0` if no match.
pub fn matchStickyPattern(pattern: []const u8, input: []const u8, offset: usize, case_insensitive: bool): usize {
    let start: usize = 0;
    let idx: usize = 0;
    let in_class = false;

    while (idx <= pattern.len) {
        const at_end = idx == pattern.len;
        if (!at_end) {
            if (pattern[idx] == '\\' && idx + 1 < pattern.len) {
                idx += 2;
                continue;
            }
            if (pattern[idx] == '[') {
                in_class = true;
            } else if (pattern[idx] == ']') {
                in_class = false;
            }
        }

        if (at_end || (!in_class && pattern[idx] == '|')) {
            const branch = pattern[start..idx];
            if (end_pos := matchSeq(branch, 0, input, offset, case_insensitive)) {
                if (end_pos > offset) {
                    return end_pos - offset;
                }
            }
            start = idx + 1;
        }
        idx += 1;
    }
    return 0;
}

fn applyReplaceTemplate(allocator: std.mem.Allocator, matched: []const u8, template: []const u8): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < template.len) {
        if (template[i] == '$' && i + 1 < template.len) {
            if (template[i + 1] == '&') {
                try out.appendSlice(allocator, matched);
                i += 2;
                continue;
            }
            if (template[i + 1] == '$') {
                try out.append(allocator, '$');
                i += 2;
                continue;
            }
        }
        try out.append(allocator, template[i]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

fn hasFlag(flags: []const u8, target: u8): bool {
    for (c of flags) {
        if (c == target) {
            return true;
        }
    }
    return false;
}

/// Composable sticky lexer created by `createLexer`.
pub struct Lexer {
    rules: []const Rule,
    state: []const u8,
    options: Options,

    /// Validate `rules` and construct a `Lexer`.
    pub static fn init(rules: []const Rule, state: []const u8, options: Options): anyerror!Lexer {
        for (rule of rules) {
            if (rule.name.len == 0) {
                return LeacError.EmptyRuleName;
            }
            switch (rule.kind) {
                RuleKind.exact_str(s) => {
                    if (s.len == 0) {
                        return LeacError.EmptyStringRule;
                    }
                },
                RuleKind.regex(_) => {
                    if (hasFlag(rule.flags, 'g')) {
                        return LeacError.GlobalFlagNotAllowed;
                    }
                },
                else => {},
            }
        }

        return Lexer{
            rules: rules,
            state: state,
            options: options,
        };
    }

    /// Tokenize `str` starting at byte `offset` (default `0` when called from top-level).
    pub fn lex(allocator: std.mem.Allocator, str: []const u8, offset: usize): anyerror!LexerResult {
        let pos_query: PositionQuery? = null;
        if (_.options.line_numbers) {
            pos_query = try PositionQuery.init(allocator, str);
        }
        defer {
            if (pos_query != null) {
                pos_query.?.deinit();
            }
        }

        let position = Position{ line: 0, column: 0 };
        let current_index = offset;
        let tokens: std.ArrayList(Token) = .empty;
        errdefer {
            for (tok of tokens.items) {
                if (tok.text_owned) {
                    allocator.free(tok.text);
                }
            }
            tokens.deinit(allocator);
        }

        let should_pop = false;
        while (current_index < str.len && !should_pop) {
            let any_match = false;

            for (rule of _.rules) {
                let match_len: usize = 0;
                switch (rule.kind) {
                    RuleKind.exact_name => {
                        if (std.mem.startsWith(u8, str[current_index..], rule.name)) {
                            match_len = rule.name.len;
                        }
                    },
                    RuleKind.exact_str(s) => {
                        if (std.mem.startsWith(u8, str[current_index..], s)) {
                            match_len = s.len;
                        }
                    },
                    RuleKind.regex(pat) => {
                        const ci = hasFlag(rule.flags, 'i');
                        match_len = matchStickyPattern(pat, str, current_index, ci);
                    },
                    RuleKind.custom(cb) => {
                        match_len = cb(str, current_index);
                    },
                }

                if (match_len > 0) {
                    const matched_slice = str[current_index .. current_index + match_len];
                    if (!rule.discard) {
                        if (pos_query != null) {
                            position = pos_query.?.query(current_index);
                        }
                        let out_text: []const u8 = matched_slice;
                        let owned = false;
                        if (rfn := rule.replace_fn) {
                            out_text = try rfn(allocator, matched_slice);
                            owned = true;
                        } else if (rstr := rule.replace_str) {
                            out_text = try applyReplaceTemplate(allocator, matched_slice, rstr);
                            owned = true;
                        }

                        try tokens.append(allocator, Token{
                            state: _.state,
                            name: rule.name,
                            text: out_text,
                            text_owned: owned,
                            offset: current_index,
                            len: match_len,
                            line: position.line,
                            column: position.column,
                        });
                    }

                    current_index += match_len;
                    any_match = true;

                    if (sub_lexer := rule.push) {
                        let sub_res = try sub_lexer.lex(allocator, str, current_index);
                        defer sub_res.tokens.deinit(allocator);
                        for (sub_tok of sub_res.tokens.items) {
                            try tokens.append(allocator, sub_tok);
                        }
                        current_index = sub_res.offset;
                    }

                    if (rule.pop) {
                        should_pop = true;
                    }
                    break;
                }
            }

            if (!any_match) {
                break;
            }
        }

        return LexerResult{
            allocator: allocator,
            tokens: tokens,
            offset: current_index,
            complete: str.len <= current_index,
        };
    }
}

/// Create a `Lexer` with explicit `state` name and `options` (mirrors `createLexer(rules, state, options)`).
pub fn createLexer(rules: []const Rule, state: []const u8, options: Options): anyerror!Lexer {
    return Lexer.init(rules, state, options);
}

/// Create a `Lexer` with default empty `state` and `options` (mirrors `createLexer(rules, options)`).
pub fn createLexerWithOptions(rules: []const Rule, options: Options): anyerror!Lexer {
    return Lexer.init(rules, "", options);
}
