// packages/chumsky/src/regex.cp — Regex parser combinator & standalone matcher (chumsky::regex)
// Faithful port of chumsky@0.14.2 src/regex.rs with pure-CP regex engine supporting
// alternation, groups, character classes, escapes, quantifiers, and anchors.

const std = @import("std");
import { isSpace, isDigit, isAlnum, toLowerByte } from "cap:ascii";
import { SimpleSpan } from "./span.cp";
import { ParserEngine, ParserNode, Parser, matchRegexPrefix } from "./parser_core.cp";

/// Match span returned by standalone regex search helpers.
pub struct RegexMatch {
    start: usize = 0,
    end: usize = 0,
    text: string = "",

    static fn init(source: string, start: usize, end: usize): RegexMatch {
        return RegexMatch{
            start: start,
            end: end,
            text: source[start..end],
        };
    }

    fn span(): SimpleSpan {
        return SimpleSpan.new(_.start, _.end);
    }

    fn len(): usize {
        return if (_.end >= _.start) _.end - _.start else 0;
    }

    fn isEmpty(): bool {
        return _.start >= _.end;
    }
}

/// Regex matching options.
pub struct RegexFlags {
    case_insensitive: bool = false,
    dot_matches_newline: bool = false,
    multiline: bool = false,

    static fn defaultFlags(): RegexFlags {
        return RegexFlags{};
    }

    fn withCaseInsensitive(ci: bool): RegexFlags {
        let copy = _.*;
        copy.case_insensitive = ci;
        return copy;
    }

    fn withDotAll(dot_all: bool): RegexFlags {
        let copy = _.*;
        copy.dot_matches_newline = dot_all;
        return copy;
    }
}

/// Regex parser combinator (`chumsky::regex::Regex`).
pub struct Regex {
    parser: Parser,
    pattern: string,

    static fn init(engine: *ParserEngine, pattern: string): Regex! {
        const id = try engine.addNode(ParserNode{
            kind: .RegexMatch,
            name: pattern,
            text: pattern,
        });
        return Regex{
            parser: engine.parserOf(id),
            pattern: pattern,
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }

    fn getPattern(): string {
        return _.pattern;
    }
}

/// Create a regex parser matching `pattern` at the current cursor (`chumsky::regex::regex`).
pub fn regex(engine: *ParserEngine, pattern: string): Parser! {
    const r = try Regex.init(engine, pattern);
    return r.asParser();
}

/// Standalone regex engine supporting top-level `|` alternation, `(...)` grouping,
/// `[a-z]` / `[^...]` classes, `\d`/`\w`/`\s` escapes, `*`/`+`/`?`/`{n,m}` quantifiers, and `^`/`$` anchors.
pub struct RegexEngine {
    pattern: string,
    flags: RegexFlags = RegexFlags{},

    static fn compile(pattern: string): RegexEngine {
        return RegexEngine{
            pattern: pattern,
            flags: RegexFlags.defaultFlags(),
        };
    }

    static fn compileWithFlags(pattern: string, flags: RegexFlags): RegexEngine {
        return RegexEngine{
            pattern: pattern,
            flags: flags,
        };
    }

    /// Match `pattern` anchored at byte offset `start` in `text`.
    fn matchAt(text: string, start: usize): RegexMatch? {
        if (start > text.len) return null;
        if (end_off := evalAlternation(_.pattern, 0, _.pattern.len, text, start, _.flags)) {
            return RegexMatch.init(text, start, end_off);
        }
        return null;
    }

    /// Find the first match anywhere in `text`.
    fn find(text: string): RegexMatch? {
        let pos: usize = 0;
        while (pos <= text.len) : (pos += 1) {
            if (m := _.matchAt(text, pos)) {
                return m;
            }
            if (pos == text.len) break;
        }
        return null;
    }

    /// Return true if `pattern` matches anywhere in `text`.
    fn isMatch(text: string): bool {
        return _.find(text) != null;
    }

    /// Return true if `pattern` matches the entire `text` from `0` to `text.len`.
    fn isFullMatch(text: string): bool {
        if (m := _.matchAt(text, 0)) {
            return m.end == text.len;
        }
        return false;
    }

    /// Find all non-overlapping matches in `text`.
    fn findAll(alloc: std.mem.Allocator, text: string): ([]RegexMatch)! {
        let out: std.ArrayListUnmanaged(RegexMatch) = .empty;
        errdefer out.deinit(alloc);
        let pos: usize = 0;
        while (pos <= text.len) {
            if (m := _.matchAt(text, pos)) {
                try out.append(alloc, m);
                if (m.end > pos) {
                    pos = m.end;
                } else {
                    pos += 1;
                }
            } else {
                pos += 1;
            }
        }
        return out.toOwnedSlice(alloc);
    }
}

fn evalAlternation(pat: string, p_start: usize, p_end: usize, text: string, ti: usize, flags: RegexFlags): usize? {
    // Split top-level '|' branches respecting parentheses and brackets
    let branch_start = p_start;
    let i = p_start;
    let paren_depth: usize = 0;
    let in_bracket = false;
    while (i <= p_end) : (i += 1) {
        const at_end = (i == p_end);
        const is_bar = (!at_end && !in_bracket && paren_depth == 0 && pat[i] == '|');
        if (!at_end) {
            if (pat[i] == '\\' && i + 1 < p_end) {
                i += 1;
                continue;
            }
            if (pat[i] == '[' && !in_bracket) {
                in_bracket = true;
            } else if (pat[i] == ']' && in_bracket) {
                in_bracket = false;
            } else if (!in_bracket) {
                if (pat[i] == '(') paren_depth += 1;
                if (pat[i] == ')' && paren_depth > 0) paren_depth -= 1;
            }
        }
        if (at_end || is_bar) {
            if (res := evalSeq(pat, branch_start, i, text, ti, flags)) {
                return res;
            }
            branch_start = i + 1;
        }
    }
    return null;
}

fn evalSeq(pat: string, pi: usize, p_end: usize, text: string, ti: usize, flags: RegexFlags): usize? {
    if (pi >= p_end) return ti;
    // Anchors
    if (pat[pi] == '^') {
        if (ti == 0 || (flags.multiline && ti > 0 && text[ti - 1] == '\n')) {
            return evalSeq(pat, pi + 1, p_end, text, ti, flags);
        }
        return null;
    }
    if (pat[pi] == '$') {
        if (ti == text.len || (flags.multiline && ti < text.len && text[ti] == '\n')) {
            return evalSeq(pat, pi + 1, p_end, text, ti, flags);
        }
        return null;
    }

    // Group '(...)'
    if (pat[pi] == '(') {
        let depth: usize = 1;
        let j = pi + 1;
        let in_b = false;
        while (j < p_end && depth > 0) : (j += 1) {
            if (pat[j] == '\\' && j + 1 < p_end) {
                j += 1;
                continue;
            }
            if (pat[j] == '[' && !in_b) in_b = true;
            else if (pat[j] == ']' && in_b) in_b = false;
            else if (!in_b) {
                if (pat[j] == '(') depth += 1;
                else if (pat[j] == ')') depth -= 1;
            }
        }
        const close_pos = if (depth == 0) j - 1 else p_end;
        const after_group = if (depth == 0) j else p_end;
        const q = parseQuantifier(pat, after_group, p_end);
        return evalGroupQuant(pat, pi + 1, close_pos, q.next_pi, p_end, q.min, q.max, text, ti, flags, 0);
    }

    // Single atom (char, escape, class, dot)
    let atom_end = pi + 1;
    if (pat[pi] == '\\' && pi + 1 < p_end) {
        atom_end = pi + 2;
    } else if (pat[pi] == '[') {
        let j = pi + 1;
        if (j < p_end && pat[j] == '^') j += 1;
        while (j < p_end && pat[j] != ']') : (j += 1) {}
        atom_end = if (j < p_end) j + 1 else p_end;
    }
    const q = parseQuantifier(pat, atom_end, p_end);
    const atom = pat[pi..atom_end];

    // Collect maximum greedy matches for atom
    let max_count: usize = 0;
    while (ti + max_count < text.len && max_count < q.max) {
        if (!matchAtomWithFlags(atom, text[ti + max_count], flags)) break;
        max_count += 1;
    }
    if (max_count < q.min) return null;
    let cur = max_count;
    while (true) {
        if (res := evalSeq(pat, q.next_pi, p_end, text, ti + cur, flags)) return res;
        if (cur == q.min) break;
        cur -= 1;
    }
    return null;
}

fn evalGroupQuant(pat: string, g_start: usize, g_end: usize, after_pi: usize, p_end: usize, min_rep: usize, max_rep: usize, text: string, ti: usize, flags: RegexFlags, count: usize): usize? {
    if (count < max_rep) {
        if (next_ti := evalAlternation(pat, g_start, g_end, text, ti, flags)) {
            if (next_ti > ti) {
                if (res := evalGroupQuant(pat, g_start, g_end, after_pi, p_end, min_rep, max_rep, text, next_ti, flags, count + 1)) {
                    return res;
                }
            }
        }
    }
    if (count >= min_rep) {
        return evalSeq(pat, after_pi, p_end, text, ti, flags);
    }
    return null;
}

struct QuantSpec {
    min: usize = 1,
    max: usize = 1,
    next_pi: usize = 0,
}

fn parseQuantifier(pat: string, pi: usize, p_end: usize): QuantSpec {
    if (pi >= p_end) return QuantSpec{ min: 1, max: 1, next_pi: pi };
    const ch = pat[pi];
    if (ch == '*') return QuantSpec{ min: 0, max: 1000000, next_pi: pi + 1 };
    if (ch == '+') return QuantSpec{ min: 1, max: 1000000, next_pi: pi + 1 };
    if (ch == '?') return QuantSpec{ min: 0, max: 1, next_pi: pi + 1 };
    if (ch == '{') {
        let j = pi + 1;
        let n1: usize = 0;
        let has_n1 = false;
        while (j < p_end && isDigit(pat[j])) : (j += 1) {
            n1 = n1 * 10 + usize(pat[j] - '0');
            has_n1 = true;
        }
        if (has_n1 && j < p_end && pat[j] == '}') {
            return QuantSpec{ min: n1, max: n1, next_pi: j + 1 };
        }
        if (has_n1 && j < p_end && pat[j] == ',') {
            j += 1;
            let n2: usize = 0;
            let has_n2 = false;
            while (j < p_end && isDigit(pat[j])) : (j += 1) {
                n2 = n2 * 10 + usize(pat[j] - '0');
                has_n2 = true;
            }
            if (j < p_end && pat[j] == '}') {
                return QuantSpec{
                    min: n1,
                    max: if (has_n2) n2 else 1000000,
                    next_pi: j + 1,
                };
            }
        }
    }
    return QuantSpec{ min: 1, max: 1, next_pi: pi };
}

fn matchAtomWithFlags(atom: string, b: u8, flags: RegexFlags): bool {
    if (atom.len == 0) return false;
    if (atom.len == 1) {
        if (atom[0] == '.') {
            return flags.dot_matches_newline || b != '\n';
        }
        if (flags.case_insensitive) {
            return toLowerByte(atom[0]) == toLowerByte(b);
        }
        return atom[0] == b;
    }
    if (atom[0] == '\\' && atom.len == 2) {
        return switch (atom[1]) {
            'd' => isDigit(b),
            'D' => !isDigit(b),
            'w' => isAlnum(b) || b == '_',
            'W' => !(isAlnum(b) || b == '_'),
            's' => isSpace(b),
            'S' => !isSpace(b),
            'n' => b == '\n',
            'r' => b == '\r',
            't' => b == '\t',
            else => if (flags.case_insensitive) toLowerByte(atom[1]) == toLowerByte(b) else atom[1] == b,
        };
    }
    if (atom[0] == '[' && atom[atom.len - 1] == ']') {
        let negated = false;
        let idx: usize = 1;
        if (idx < atom.len - 1 && atom[idx] == '^') {
            negated = true;
            idx += 1;
        }
        const tb = if (flags.case_insensitive) toLowerByte(b) else b;
        let found = false;
        while (idx < atom.len - 1) {
            if (idx + 2 < atom.len - 1 && atom[idx + 1] == '-') {
                const lo = if (flags.case_insensitive) toLowerByte(atom[idx]) else atom[idx];
                const hi = if (flags.case_insensitive) toLowerByte(atom[idx + 2]) else atom[idx + 2];
                if (tb >= lo && tb <= hi) {
                    found = true;
                    break;
                }
                idx += 3;
            } else {
                const ch = if (flags.case_insensitive) toLowerByte(atom[idx]) else atom[idx];
                if (tb == ch) {
                    found = true;
                    break;
                }
                idx += 1;
            }
        }
        return if (negated) !found else found;
    }
    return false;
}
