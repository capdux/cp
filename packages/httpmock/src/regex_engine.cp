// packages/httpmock/src/regex_engine.cp
// Pure-CP regular expression compiler and matcher engine supporting literals,
// wildcards, anchors (^/$), quantifiers (*, +, ?, {m,n}, lazy variants),
// character classes ([a-z], [^...], \d, \w, \s, \D, \W, \S), alternation (|),
// grouping ((...), (?:...)), inline flags ((?i), (?-i)), and unmatched-length scoring
// for httpmock regex distance calculations.
const std = @import("std");
import { isDigit, isAlpha, isAlnum, isSpace } from "cap:ascii";

pub const RegexError = error {
    EmptyPattern,
    UnclosedGroup,
    UnmatchedCloseParen,
    UnclosedCharClass,
    InvalidQuantifier,
    InvalidEscape,
    PatternTooComplex,
    OutOfMemory,
};

pub const MatchSpan = struct {
    start: usize,
    end: usize,

    pub fn len(): usize {
        return _.end - _.start;
    }

    pub fn slice(haystack: []const u8): []const u8 {
        if (_.start > haystack.len || _.end > haystack.len || _.start > _.end) {
            return "";
        }
        return haystack[_.start.._.end];
    }
};

pub const CharRange = struct {
    lo: u8,
    hi: u8,
};

pub const CharClass = struct {
    negated: bool = false,
    case_insensitive: bool = false,
    ranges: std.ArrayListUnmanaged(CharRange) = .empty,
    include_digits: bool = false,
    include_non_digits: bool = false,
    include_word: bool = false,
    include_non_word: bool = false,
    include_space: bool = false,
    include_non_space: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ranges.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): CharClass! {
        let out = CharClass {
            negated: _.negated,
            case_insensitive: _.case_insensitive,
            ranges: .empty,
            include_digits: _.include_digits,
            include_non_digits: _.include_non_digits,
            include_word: _.include_word,
            include_non_word: _.include_non_word,
            include_space: _.include_space,
            include_non_space: _.include_non_space,
        };
        errdefer out.deinit(alloc);
        try out.ranges.appendSlice(alloc, _.ranges.items);
        return out;
    }

    pub fn matches(c: u8): bool {
        let hit = false;
        if (_.include_digits && isDigit(c)) hit = true;
        if (_.include_non_digits && !isDigit(c)) hit = true;
        if (_.include_word && isWordByte(c)) hit = true;
        if (_.include_non_word && !isWordByte(c)) hit = true;
        if (_.include_space && isSpace(c)) hit = true;
        if (_.include_non_space && !isSpace(c)) hit = true;
        if (!hit) {
            const lc = if (_.case_insensitive) std.ascii.toLower(c) else c;
            for (r of _.ranges.items) {
                if (_.case_insensitive) {
                    const rlo = std.ascii.toLower(r.lo);
                    const rhi = std.ascii.toLower(r.hi);
                    if (lc >= rlo && lc <= rhi) {
                        hit = true;
                        break;
                    }
                    if (c >= r.lo && c <= r.hi) {
                        hit = true;
                        break;
                    }
                } else {
                    if (c >= r.lo && c <= r.hi) {
                        hit = true;
                        break;
                    }
                }
            }
        }
        return if (_.negated) !hit else hit;
    }
};

fn isWordByte(c: u8): bool {
    return isAlnum(c) || c == '_';
}

pub enum NodeKind: u8 {
    Empty,
    Literal,
    AnyChar,
    StartAnchor,
    EndAnchor,
    WordBoundary,
    NonWordBoundary,
    CharClassNode,
    Sequence,
    Alternation,
    Quantifier,
    Group,
}

pub const AstNode = struct {
    kind: NodeKind,
    literal: u8 = 0,
    case_insensitive: bool = false,
    dot_matches_newline: bool = false,
    char_class_idx: usize = 0,
    min_rep: usize = 0,
    max_rep: usize? = null,
    lazy: bool = false,
    child: usize = 0,
    children_start: usize = 0,
    children_len: usize = 0,
};

pub const CompiledRegex = struct {
    alloc: std.mem.Allocator,
    pattern: []u8,
    nodes: std.ArrayListUnmanaged(AstNode) = .empty,
    child_indices: std.ArrayListUnmanaged(usize) = .empty,
    char_classes: std.ArrayListUnmanaged(CharClass) = .empty,
    root: usize = 0,
    default_case_insensitive: bool = false,
    default_dot_all: bool = false,

    pub static fn compile(alloc: std.mem.Allocator, pattern: []const u8): CompiledRegex! {
        let pat_copy = try alloc.dupe(u8, pattern);
        errdefer alloc.free(pat_copy);

        let re = CompiledRegex {
            alloc: alloc,
            pattern: pat_copy,
            nodes: .empty,
            child_indices: .empty,
            char_classes: .empty,
            root: 0,
            default_case_insensitive: false,
            default_dot_all: false,
        };
        errdefer re.deinit();

        let parser = RegexParser {
            re: &re,
            src: pattern,
            pos: 0,
            case_insensitive: false,
            dot_all: false,
            depth: 0,
        };
        re.root = try parser.parseAlternation();
        if (parser.pos < parser.src.len) {
            return error.UnmatchedCloseParen;
        }
        return re;
    }

    pub fn deinit(*_) {
        for (*cc of _.char_classes.items) {
            cc.deinit(_.alloc);
        }
        _.char_classes.deinit(_.alloc);
        _.child_indices.deinit(_.alloc);
        _.nodes.deinit(_.alloc);
        if (_.pattern.len > 0) {
            _.alloc.free(_.pattern);
        }
        _.pattern = "";
    }

    pub fn clone(alloc: std.mem.Allocator): CompiledRegex! {
        return try CompiledRegex.compile(alloc, _.pattern);
    }

    pub fn asStr(): []const u8 {
        return _.pattern;
    }

    pub fn isMatch(text: []const u8): bool {
        return _.find(text) != null;
    }

    pub fn find(text: []const u8): MatchSpan? {
        return _.findAt(text, 0);
    }

    pub fn findAt(text: []const u8, start_offset: usize): MatchSpan? {
        if (start_offset > text.len) return null;
        let i: usize = start_offset;
        while (i <= text.len) : (i += 1) {
            let steps: usize = 0;
            if (end_pos := _.matchNode(_.root, text, i, &steps)) {
                return MatchSpan { start: i, end: end_pos };
            }
            if (i == text.len) break;
        }
        return null;
    }

    pub fn findFullMatch(text: []const u8): MatchSpan? {
        let steps: usize = 0;
        if (end_pos := _.matchNode(_.root, text, 0, &steps)) {
            if (end_pos == text.len) {
                return MatchSpan { start: 0, end: end_pos };
            }
        }
        return null;
    }

    pub fn findAll(alloc: std.mem.Allocator, text: []const u8): std.ArrayListUnmanaged(MatchSpan)! {
        let out: std.ArrayListUnmanaged(MatchSpan) = .empty;
        errdefer out.deinit(alloc);

        let pos: usize = 0;
        while (pos <= text.len) {
            if (span := _.findAt(text, pos)) {
                try out.append(alloc, span);
                if (span.end == pos) {
                    if (pos == text.len) break;
                    pos += 1;
                } else {
                    pos = span.end;
                }
            } else {
                break;
            }
        }
        return out;
    }

    /// Computes total number of bytes in `text` NOT covered by any non-overlapping match.
    /// Mirrors `httpmock::server::matchers::comparison::regex_unmatched_length`.
    pub fn unmatchedLength(text: []const u8): usize {
        let matched: usize = 0;
        let pos: usize = 0;
        while (pos <= text.len) {
            if (span := _.findAt(text, pos)) {
                matched += span.end - span.start;
                if (span.end == pos) {
                    if (pos == text.len) break;
                    pos += 1;
                } else {
                    pos = span.end;
                }
            } else {
                break;
            }
        }
        if (matched >= text.len) return 0;
        return text.len - matched;
    }

    fn matchNode(node_idx: usize, text: []const u8, pos: usize, steps: *usize): usize? {
        steps.* += 1;
        if (steps.* > 250000) return null;
        if (node_idx >= _.nodes.items.len) return null;

        const node = _.nodes.items[node_idx];
        switch (node.kind) {
            NodeKind.Empty => return pos,
            NodeKind.Literal => {
                if (pos >= text.len) return null;
                const c = text[pos];
                if (node.case_insensitive) {
                    if (std.ascii.toLower(c) == std.ascii.toLower(node.literal)) {
                        return pos + 1;
                    }
                    return null;
                }
                if (c == node.literal) return pos + 1;
                return null;
            },
            NodeKind.AnyChar => {
                if (pos >= text.len) return null;
                if (!node.dot_matches_newline && text[pos] == '\n') return null;
                return pos + 1;
            },
            NodeKind.StartAnchor => {
                if (pos == 0) return pos;
                return null;
            },
            NodeKind.EndAnchor => {
                if (pos == text.len) return pos;
                return null;
            },
            NodeKind.WordBoundary => {
                const prev_word = pos > 0 && isWordByte(text[pos - 1]);
                const next_word = pos < text.len && isWordByte(text[pos]);
                if (prev_word != next_word) return pos;
                return null;
            },
            NodeKind.NonWordBoundary => {
                const prev_word = pos > 0 && isWordByte(text[pos - 1]);
                const next_word = pos < text.len && isWordByte(text[pos]);
                if (prev_word == next_word) return pos;
                return null;
            },
            NodeKind.CharClassNode => {
                if (pos >= text.len) return null;
                const cc = _.char_classes.items[node.char_class_idx];
                if (cc.matches(text[pos])) return pos + 1;
                return null;
            },
            NodeKind.Group => {
                return _.matchNode(node.child, text, pos, steps);
            },
            NodeKind.Sequence => {
                return _.matchSeqFrom(node.children_start, node.children_len, 0, text, pos, steps);
            },
            NodeKind.Alternation => {
                let i: usize = 0;
                while (i < node.children_len) : (i += 1) {
                    const alt_idx = _.child_indices.items[node.children_start + i];
                    if (end_pos := _.matchNode(alt_idx, text, pos, steps)) {
                        return end_pos;
                    }
                }
                return null;
            },
            NodeKind.Quantifier => {
                return _.matchQuantifierSolo(node, text, pos, steps);
            },
        }
    }

    fn matchSeqFrom(
        start: usize,
        len: usize,
        offset: usize,
        text: []const u8,
        pos: usize,
        steps: *usize,
    ): usize? {
        if (offset >= len) return pos;
        const elem_idx = _.child_indices.items[start + offset];
        const elem = _.nodes.items[elem_idx];

        if (elem.kind == NodeKind.Quantifier) {
            return _.matchQuantifierThenSeq(elem, start, len, offset + 1, text, pos, steps);
        }
        if (elem.kind == NodeKind.Alternation) {
            let i: usize = 0;
            while (i < elem.children_len) : (i += 1) {
                const alt_idx = _.child_indices.items[elem.children_start + i];
                if (mid := _.matchNode(alt_idx, text, pos, steps)) {
                    if (final_pos := _.matchSeqFrom(start, len, offset + 1, text, mid, steps)) {
                        return final_pos;
                    }
                }
            }
            return null;
        }

        if (mid := _.matchNode(elem_idx, text, pos, steps)) {
            return _.matchSeqFrom(start, len, offset + 1, text, mid, steps);
        }
        return null;
    }

    fn matchQuantifierSolo(node: AstNode, text: []const u8, pos: usize, steps: *usize): usize? {
        const empty_start: usize = 0;
        return _.matchQuantifierThenSeq(node, empty_start, 0, 0, text, pos, steps);
    }

    fn matchQuantifierThenSeq(
        node: AstNode,
        seq_start: usize,
        seq_len: usize,
        next_offset: usize,
        text: []const u8,
        pos: usize,
        steps: *usize,
    ): usize? {
        // Collect positions reached after 0, 1, 2, ... repetitions up to max_rep.
        let positions: [512]usize = undefined;
        let count: usize = 0;
        positions[0] = pos;
        count = 1;

        const hard_cap: usize = 511;
        const max_limit: usize = if (m := node.max_rep) (if (m < hard_cap) m else hard_cap) else hard_cap;

        let cur = pos;
        let reps: usize = 0;
        while (reps < max_limit) {
            if (next_pos := _.matchNode(node.child, text, cur, steps)) {
                reps += 1;
                positions[count] = next_pos;
                count += 1;
                if (next_pos == cur) {
                    // Zero-width match: stop advancing to avoid infinite loop.
                    break;
                }
                cur = next_pos;
            } else {
                break;
            }
        }

        if (reps < node.min_rep) return null;

        if (node.lazy) {
            let r: usize = node.min_rep;
            while (r < count) : (r += 1) {
                if (final_pos := _.matchSeqFrom(seq_start, seq_len, next_offset, text, positions[r], steps)) {
                    return final_pos;
                }
            }
            return null;
        } else {
            let r: usize = count;
            while (r > node.min_rep) {
                r -= 1;
                if (final_pos := _.matchSeqFrom(seq_start, seq_len, next_offset, text, positions[r], steps)) {
                    return final_pos;
                }
            }
            return null;
        }
    }

    fn addNode(*_, node: AstNode): usize! {
        const idx = _.nodes.items.len;
        try _.nodes.append(_.alloc, node);
        return idx;
    }

    fn addCharClass(*_, cc: CharClass): usize! {
        const idx = _.char_classes.items.len;
        try _.char_classes.append(_.alloc, cc);
        return idx;
    }
};

const RegexParser = struct {
    re: *CompiledRegex,
    src: []const u8,
    pos: usize,
    case_insensitive: bool,
    dot_all: bool,
    depth: usize,

    fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn advance(*_): u8? {
        if (_.pos >= _.src.len) return null;
        const c = _.src[_.pos];
        _.pos += 1;
        return c;
    }

    fn parseAlternation(*_): usize! {
        _.depth += 1;
        if (_.depth > 128) return error.PatternTooComplex;
        defer _.depth -= 1;

        let branches: std.ArrayListUnmanaged(usize) = .empty;
        defer branches.deinit(_.re.alloc);

        const first = try _.parseSequence();
        try branches.append(_.re.alloc, first);

        while (c := _.peek()) {
            if (c != '|') break;
            _.pos += 1;
            const next_branch = try _.parseSequence();
            try branches.append(_.re.alloc, next_branch);
        }

        if (branches.items.len == 1) {
            return branches.items[0];
        }

        const start = _.re.child_indices.items.len;
        try _.re.child_indices.appendSlice(_.re.alloc, branches.items);
        return try _.re.addNode(AstNode {
            kind: NodeKind.Alternation,
            children_start: start,
            children_len: branches.items.len,
        });
    }

    fn parseSequence(*_): usize! {
        let items: std.ArrayListUnmanaged(usize) = .empty;
        defer items.deinit(_.re.alloc);

        while (c := _.peek()) {
            if (c == ')' || c == '|') break;
            const atom = try _.parseQuantifiedAtom();
            try items.append(_.re.alloc, atom);
        }

        if (items.items.len == 0) {
            return try _.re.addNode(AstNode { kind: NodeKind.Empty });
        }
        if (items.items.len == 1) {
            return items.items[0];
        }

        const start = _.re.child_indices.items.len;
        try _.re.child_indices.appendSlice(_.re.alloc, items.items);
        return try _.re.addNode(AstNode {
            kind: NodeKind.Sequence,
            children_start: start,
            children_len: items.items.len,
        });
    }

    fn parseQuantifiedAtom(*_): usize! {
        let atom = try _.parseAtom();

        while (c := _.peek()) {
            if (c == '*') {
                _.pos += 1;
                let lazy = false;
                if (nxt := _.peek()) {
                    if (nxt == '?') {
                        lazy = true;
                        _.pos += 1;
                    }
                }
                atom = try _.re.addNode(AstNode {
                    kind: NodeKind.Quantifier,
                    min_rep: 0,
                    max_rep: null,
                    lazy: lazy,
                    child: atom,
                });
            } else if (c == '+') {
                _.pos += 1;
                let lazy = false;
                if (nxt := _.peek()) {
                    if (nxt == '?') {
                        lazy = true;
                        _.pos += 1;
                    }
                }
                atom = try _.re.addNode(AstNode {
                    kind: NodeKind.Quantifier,
                    min_rep: 1,
                    max_rep: null,
                    lazy: lazy,
                    child: atom,
                });
            } else if (c == '?') {
                _.pos += 1;
                let lazy = false;
                if (nxt := _.peek()) {
                    if (nxt == '?') {
                        lazy = true;
                        _.pos += 1;
                    }
                }
                atom = try _.re.addNode(AstNode {
                    kind: NodeKind.Quantifier,
                    min_rep: 0,
                    max_rep: 1,
                    lazy: lazy,
                    child: atom,
                });
            } else if (c == '{') {
                const saved = _.pos;
                if (q := _.tryParseBraceQuantifier(atom)) {
                    atom = q;
                } else {
                    _.pos = saved;
                    break;
                }
            } else {
                break;
            }
        }
        return atom;
    }

    fn tryParseBraceQuantifier(*_, child: usize): usize? {
        if (_.pos >= _.src.len || _.src[_.pos] != '{') return null;
        _.pos += 1;

        const min_val = _.parseUnsignedInt() ?? return null;
        let max_val: usize? = min_val;

        if (_.pos < _.src.len && _.src[_.pos] == ',') {
            _.pos += 1;
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                max_val = null;
            } else {
                max_val = _.parseUnsignedInt() ?? return null;
            }
        }

        if (_.pos >= _.src.len || _.src[_.pos] != '}') return null;
        _.pos += 1;

        if (mv := max_val) {
            if (mv < min_val) return null;
        }

        let lazy = false;
        if (_.pos < _.src.len && _.src[_.pos] == '?') {
            lazy = true;
            _.pos += 1;
        }

        return _.re.addNode(AstNode {
            kind: NodeKind.Quantifier,
            min_rep: min_val,
            max_rep: max_val,
            lazy: lazy,
            child: child,
        }) catch return null;
    }

    fn parseUnsignedInt(*_): usize? {
        const start = _.pos;
        let val: usize = 0;
        while (_.pos < _.src.len && isDigit(_.src[_.pos])) {
            const d: usize = _.src[_.pos] - '0';
            if (val > 100000) return null;
            val = val * 10 + d;
            _.pos += 1;
        }
        if (_.pos == start) return null;
        return val;
    }

    fn parseAtom(*_): usize! {
        const c = _.advance() ?? return error.EmptyPattern;
        switch (c) {
            '^' => return try _.re.addNode(AstNode { kind: NodeKind.StartAnchor }),
            '$' => return try _.re.addNode(AstNode { kind: NodeKind.EndAnchor }),
            '.' => return try _.re.addNode(AstNode {
                kind: NodeKind.AnyChar,
                dot_matches_newline: _.dot_all,
            }),
            '(' => return try _.parseGroup(),
            '[' => return try _.parseCharClass(),
            '\\' => return try _.parseEscape(),
            else => return try _.re.addNode(AstNode {
                kind: NodeKind.Literal,
                literal: c,
                case_insensitive: _.case_insensitive,
            }),
        }
    }

    fn parseGroup(*_): usize! {
        const saved_ci = _.case_insensitive;
        const saved_dot = _.dot_all;

        if (_.pos < _.src.len && _.src[_.pos] == '?') {
            _.pos += 1;
            if (_.pos < _.src.len && _.src[_.pos] == ':') {
                _.pos += 1;
            } else {
                // Inline flags: (?i), (?s), (?-i), (?i:...)
                let neg = false;
                while (_.pos < _.src.len) {
                    const fc = _.src[_.pos];
                    if (fc == ')') {
                        _.pos += 1;
                        return try _.re.addNode(AstNode { kind: NodeKind.Empty });
                    }
                    if (fc == ':') {
                        _.pos += 1;
                        break;
                    }
                    if (fc == '-') {
                        neg = true;
                        _.pos += 1;
                    } else if (fc == 'i') {
                        _.case_insensitive = !neg;
                        _.pos += 1;
                    } else if (fc == 's') {
                        _.dot_all = !neg;
                        _.pos += 1;
                    } else if (fc == 'm' || fc == 'u' || fc == 'x') {
                        _.pos += 1;
                    } else {
                        break;
                    }
                }
            }
        }

        const inner = try _.parseAlternation();
        if (_.pos >= _.src.len || _.src[_.pos] != ')') {
            return error.UnclosedGroup;
        }
        _.pos += 1;

        _.case_insensitive = saved_ci;
        _.dot_all = saved_dot;

        return try _.re.addNode(AstNode {
            kind: NodeKind.Group,
            child: inner,
        });
    }

    fn parseEscape(*_): usize! {
        const c = _.advance() ?? return error.InvalidEscape;
        switch (c) {
            'd' => {
                let cc = CharClass { include_digits: true };
                const idx = try _.re.addCharClass(cc);
                return try _.re.addNode(AstNode { kind: NodeKind.CharClassNode, char_class_idx: idx });
            },
            'D' => {
                let cc = CharClass { include_non_digits: true };
                const idx = try _.re.addCharClass(cc);
                return try _.re.addNode(AstNode { kind: NodeKind.CharClassNode, char_class_idx: idx });
            },
            'w' => {
                let cc = CharClass { include_word: true };
                const idx = try _.re.addCharClass(cc);
                return try _.re.addNode(AstNode { kind: NodeKind.CharClassNode, char_class_idx: idx });
            },
            'W' => {
                let cc = CharClass { include_non_word: true };
                const idx = try _.re.addCharClass(cc);
                return try _.re.addNode(AstNode { kind: NodeKind.CharClassNode, char_class_idx: idx });
            },
            's' => {
                let cc = CharClass { include_space: true };
                const idx = try _.re.addCharClass(cc);
                return try _.re.addNode(AstNode { kind: NodeKind.CharClassNode, char_class_idx: idx });
            },
            'S' => {
                let cc = CharClass { include_non_space: true };
                const idx = try _.re.addCharClass(cc);
                return try _.re.addNode(AstNode { kind: NodeKind.CharClassNode, char_class_idx: idx });
            },
            'b' => return try _.re.addNode(AstNode { kind: NodeKind.WordBoundary }),
            'B' => return try _.re.addNode(AstNode { kind: NodeKind.NonWordBoundary }),
            'n' => return try _.re.addNode(AstNode { kind: NodeKind.Literal, literal: '\n', case_insensitive: false }),
            'r' => return try _.re.addNode(AstNode { kind: NodeKind.Literal, literal: '\r', case_insensitive: false }),
            't' => return try _.re.addNode(AstNode { kind: NodeKind.Literal, literal: '\t', case_insensitive: false }),
            else => return try _.re.addNode(AstNode {
                kind: NodeKind.Literal,
                literal: c,
                case_insensitive: _.case_insensitive,
            }),
        }
    }

    fn parseCharClass(*_): usize! {
        let cc = CharClass {
            negated: false,
            case_insensitive: _.case_insensitive,
            ranges: .empty,
        };
        errdefer cc.deinit(_.re.alloc);

        if (_.pos < _.src.len && _.src[_.pos] == '^') {
            cc.negated = true;
            _.pos += 1;
        }

        let first = true;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ']' && !first) {
                _.pos += 1;
                const idx = try _.re.addCharClass(cc);
                return try _.re.addNode(AstNode {
                    kind: NodeKind.CharClassNode,
                    char_class_idx: idx,
                });
            }
            first = false;

            if (c == '\\' && _.pos + 1 < _.src.len) {
                _.pos += 1;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == 'd') {
                    cc.include_digits = true;
                    continue;
                } else if (esc == 'D') {
                    cc.include_non_digits = true;
                    continue;
                } else if (esc == 'w') {
                    cc.include_word = true;
                    continue;
                } else if (esc == 'W') {
                    cc.include_non_word = true;
                    continue;
                } else if (esc == 's') {
                    cc.include_space = true;
                    continue;
                } else if (esc == 'S') {
                    cc.include_non_space = true;
                    continue;
                }
                const lit: u8 = switch (esc) {
                    'n' => '\n',
                    'r' => '\r',
                    't' => '\t',
                    else => esc,
                };
                try cc.ranges.append(_.re.alloc, CharRange { lo: lit, hi: lit });
                continue;
            }

            _.pos += 1;
            if (_.pos + 1 < _.src.len && _.src[_.pos] == '-' && _.src[_.pos + 1] != ']') {
                _.pos += 1;
                let hi = _.src[_.pos];
                _.pos += 1;
                if (hi == '\\' && _.pos < _.src.len) {
                    hi = _.src[_.pos];
                    _.pos += 1;
                }
                const rlo = if (c <= hi) c else hi;
                const rhi = if (c <= hi) hi else c;
                try cc.ranges.append(_.re.alloc, CharRange { lo: rlo, hi: rhi });
            } else {
                try cc.ranges.append(_.re.alloc, CharRange { lo: c, hi: c });
            }
        }
        return error.UnclosedCharClass;
    }
};

/// Convenience helper: returns true if `pattern` matches anywhere in `text`.
pub fn regexIsMatch(alloc: std.mem.Allocator, pattern: []const u8, text: []const u8): bool! {
    let re = try CompiledRegex.compile(alloc, pattern);
    defer re.deinit();
    return re.isMatch(text);
}

/// Escape regex metacharacters in `literal` so it matches literally.
pub fn escapeRegex(alloc: std.mem.Allocator, literal: []const u8): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (c of literal) {
        if (c == '\\' || c == '.' || c == '+' || c == '*' || c == '?' ||
            c == '(' || c == ')' || c == '|' || c == '[' || c == ']' ||
            c == '{' || c == '}' || c == '^' || c == '$')
        {
            try out.append(alloc, '\\');
        }
        try out.append(alloc, c);
    }
    return try out.toOwnedSlice(alloc);
}
