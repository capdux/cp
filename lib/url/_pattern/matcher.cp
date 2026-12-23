// Source: Clean-room pure-CP implementation of WHATWG URLPattern Standard (https://urlpattern.spec.whatwg.org/)
// packages/urlpattern/src/matcher.cp — Component pattern compiler, regex engine & backtracking matcher.

import {
    MAX_GROUPS,
    URLPatternGroup,
    URLPatternComponentResult,
    upToLower,
    upEq,
    upIsAlpha,
    upIsDigit,
    upIsWord,
    upIsSpace,
    upIsIdentStart,
    upIsIdentPart,
} from "./types.cp";

pub const MAX_PARTS: usize = 64;
pub const MAX_SUB_PARTS: usize = 64;
const MAX_REGEX_ENDS: usize = 128;
const MAX_REGEX_STEPS: usize = 8000;

const NUM_GROUP_NAMES: [32]string = [
    "0", "1", "2", "3", "4", "5", "6", "7",
    "8", "9", "10", "11", "12", "13", "14", "15",
    "16", "17", "18", "19", "20", "21", "22", "23",
    "24", "25", "26", "27", "28", "29", "30", "31",
];

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PartKind {
    FixedText,
    SegmentWildcard,
    FullWildcard,
    Regexp,
    Group,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PartModifier {
    None,
    Optional,
    ZeroOrMore,
    OneOrMore,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PatternPart {
    pub kind: PartKind,
    pub modifier: PartModifier,
    pub name: string,
    pub prefix: string,
    pub value: string,
    pub sub_start: usize,
    pub sub_count: usize,
}

fn emptyPart(): PatternPart {
    return PatternPart{
        kind: PartKind.FixedText,
        modifier: PartModifier.None,
        name: "",
        prefix: "",
        value: "",
        sub_start: 0,
        sub_count: 0,
    };
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CompiledComponent {
    pub raw: string,
    pub delimiter: u8,
    pub ignore_case: bool,
    pub has_regexp_groups: bool,
    pub parts: [MAX_PARTS]PatternPart,
    pub part_count: usize,
    pub sub_parts: [MAX_SUB_PARTS]PatternPart,
    pub sub_part_count: usize,
    pub ok: bool,
}

fn failCompiled(raw: string, delim: u8, ic: bool): CompiledComponent {
    return CompiledComponent{
        raw: raw,
        delimiter: delim,
        ignore_case: ic,
        has_regexp_groups: false,
        parts: [emptyPart(); MAX_PARTS],
        part_count: 0,
        sub_parts: [emptyPart(); MAX_SUB_PARTS],
        sub_part_count: 0,
        ok: false,
    };
}

fn charEq(a: u8, b: u8, ignore_case: bool): bool {
    if (ignore_case) return upToLower(a) == upToLower(b);
    return a == b;
}

fn delimSlice(d: u8): string {
    if (d == '/') return "/";
    if (d == '.') return ".";
    return "";
}

fn parseModifier(s: string, pos: usize): PartModifier {
    if (pos >= s.len) return PartModifier.None;
    const c = s[pos];
    if (c == '?') return PartModifier.Optional;
    if (c == '*') return PartModifier.ZeroOrMore;
    if (c == '+') return PartModifier.OneOrMore;
    return PartModifier.None;
}

fn findMatchingParen(s: string, open_pos: usize): usize? {
    let i = open_pos + 1;
    let depth: usize = 1;
    let in_class = false;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\\') {
            i += 1;
            continue;
        }
        if (in_class) {
            if (c == ']') in_class = false;
            continue;
        }
        if (c == '[') {
            in_class = true;
        } else if (c == '(') {
            depth += 1;
        } else if (c == ')') {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

fn findMatchingBrace(s: string, open_pos: usize): usize? {
    let i = open_pos + 1;
    let depth: usize = 1;
    let paren_depth: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\\') {
            i += 1;
            continue;
        }
        if (c == '(') {
            paren_depth += 1;
        } else if (c == ')' && paren_depth > 0) {
            paren_depth -= 1;
        } else if (paren_depth == 0) {
            if (c == '{') {
                depth += 1;
            } else if (c == '}') {
                depth -= 1;
                if (depth == 0) return i;
            }
        }
    }
    return null;
}

/// Extract trailing delimiter from the last FixedText part as an implicit prefix (per WHATWG URLPattern).
fn stealImplicitPrefix(parts: []PatternPart, part_count: *usize, delimiter: u8): string {
    if (delimiter == 0 || part_count.* == 0) return "";
    const last_idx = part_count.* - 1;
    if (parts[last_idx].kind != PartKind.FixedText) return "";
    const val = parts[last_idx].value;
    if (val.len == 0) return "";
    // Do not steal if escaped (e.g. `\/`)
    if (val[val.len - 1] != delimiter) return "";
    if (val.len >= 2 && val[val.len - 2] == '\\') return "";
    if (val.len == 1) {
        part_count.* -= 1;
    } else {
        let prev = parts[last_idx];
        prev.value = val[0 .. val.len - 1];
        parts[last_idx] = prev;
    }
    return delimSlice(delimiter);
}

/// Validates a WHATWG URLPattern regexp group body `(...)`:
/// - Must be non-empty ASCII only (WHATWG URLPattern §4.2)
/// - No dangling trailing backslash
/// - Balanced character classes `[...]` (no unclosed `[`)
/// - No nested capturing groups (only `(?:...)`, `(?=...)`, `(?!...)`, `(?<=...)`, `(?<!...)` allowed)
/// - No leading unescaped quantifier (`*`, `+`, `?`) at start of group/sub-group/alternation
fn validateRegExpGroup(re: string): bool {
    if (re.len == 0) return false;
    let i: usize = 0;
    let in_class = false;
    let paren_depth: usize = 0;
    let at_atom_start = true;
    while (i < re.len) : (i += 1) {
        const c = re[i];
        if (c >= 0x80) return false;
        if (c == '\\') {
            if (i + 1 >= re.len) return false;
            if (re[i + 1] >= 0x80) return false;
            i += 1;
            at_atom_start = false;
            continue;
        }
        if (in_class) {
            if (c == ']') {
                in_class = false;
                at_atom_start = false;
            }
            continue;
        }
        if (c == '[') {
            in_class = true;
            continue;
        }
        if (c == '(') {
            // Nested capturing groups are forbidden in WHATWG URLPattern; must start with `(?`
            if (i + 1 >= re.len || re[i + 1] != '?') return false;
            paren_depth += 1;
            i += 1;
            if (i + 1 < re.len && (re[i + 1] == ':' || re[i + 1] == '=' || re[i + 1] == '!')) {
                i += 1;
            } else if (i + 2 < re.len && re[i + 1] == '<' && (re[i + 2] == '=' || re[i + 2] == '!')) {
                i += 2;
            } else {
                // Invalid `(?...)` syntax (e.g. named nested group `(?<foo>...)`)
                return false;
            }
            at_atom_start = true;
            continue;
        }
        if (c == ')') {
            if (paren_depth == 0) return false;
            paren_depth -= 1;
            at_atom_start = false;
            continue;
        }
        if (c == '|') {
            at_atom_start = true;
            continue;
        }
        if (at_atom_start && (c == '*' || c == '+' || c == '?')) {
            return false;
        }
        at_atom_start = false;
    }
    return !in_class && paren_depth == 0;
}

fn hasDuplicateGroupName(parts: []const PatternPart, count: usize, sub_parts: []const PatternPart, sub_count: usize): bool {
    let names: [64]string = [""; 64];
    let n: usize = 0;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const nm = parts[i].name;
        if (nm.len > 0) {
            let j: usize = 0;
            while (j < n) : (j += 1) {
                if (upEq(names[j], nm)) return true;
            }
            if (n < names.len) {
                names[n] = nm;
                n += 1;
            }
        }
    }
    i = 0;
    while (i < sub_count) : (i += 1) {
        const nm = sub_parts[i].name;
        if (nm.len > 0) {
            let j: usize = 0;
            while (j < n) : (j += 1) {
                if (upEq(names[j], nm)) return true;
            }
            if (n < names.len) {
                names[n] = nm;
                n += 1;
            }
        }
    }
    return false;
}

fn parsePartSeq(
    pattern: string,
    delimiter: u8,
    allow_groups: bool,
    out_parts: []PatternPart,
    out_count: *usize,
    sub_parts: []PatternPart,
    sub_count: *usize,
    next_num_group: *usize,
    has_regexp: *bool,
): bool {
    let i: usize = 0;
    let fixed_start: usize = 0;
    let in_fixed = false;

    while (i < pattern.len) {
        const c = pattern[i];

        if (c == '\\') {
            if (i + 1 >= pattern.len) return false;
            if (!in_fixed) {
                fixed_start = i;
                in_fixed = true;
            }
            i += 2;
            continue;
        }

        if (c == ':' || c == '(' || c == '*' || (allow_groups && c == '{')) {
            // Flush pending fixed text
            if (in_fixed) {
                if (out_count.* >= out_parts.len) return false;
                out_parts[out_count.*] = PatternPart{
                    kind: PartKind.FixedText,
                    modifier: PartModifier.None,
                    name: "",
                    prefix: "",
                    value: pattern[fixed_start..i],
                    sub_start: 0,
                    sub_count: 0,
                };
                out_count.* += 1;
                in_fixed = false;
            }

            if (c == '*') {
                i += 1;
                const prefix = if (allow_groups) stealImplicitPrefix(out_parts, out_count, delimiter) else "";
                const mod = parseModifier(pattern, i);
                if (mod != PartModifier.None) i += 1;

                const gname = if (next_num_group.* < NUM_GROUP_NAMES.len) NUM_GROUP_NAMES[next_num_group.*] else "31";
                next_num_group.* += 1;
                if (out_count.* >= out_parts.len) return false;
                out_parts[out_count.*] = PatternPart{
                    kind: PartKind.FullWildcard,
                    modifier: mod,
                    name: gname,
                    prefix: prefix,
                    value: "",
                    sub_start: 0,
                    sub_count: 0,
                };
                out_count.* += 1;
                continue;
            }

            if (c == ':') {
                // Named parameter `:name` or `:name(regex)`
                const name_start = i + 1;
                if (name_start >= pattern.len || !upIsIdentStart(pattern[name_start])) {
                    return false;
                }
                let name_end = name_start + 1;
                while (name_end < pattern.len && upIsIdentPart(pattern[name_end])) : (name_end += 1) {}
                const name = pattern[name_start..name_end];
                i = name_end;

                const prefix = if (allow_groups) stealImplicitPrefix(out_parts, out_count, delimiter) else "";

                let kind = PartKind.SegmentWildcard;
                let regex_val: string = "";
                if (i < pattern.len && pattern[i] == '(') {
                    const close_p = findMatchingParen(pattern, i) ?? return false;
                    kind = PartKind.Regexp;
                    regex_val = pattern[i + 1 .. close_p];
                    if (!validateRegExpGroup(regex_val)) return false;
                    has_regexp.* = true;
                    i = close_p + 1;
                }

                const mod = parseModifier(pattern, i);
                if (mod != PartModifier.None) i += 1;

                if (out_count.* >= out_parts.len) return false;
                out_parts[out_count.*] = PatternPart{
                    kind: kind,
                    modifier: mod,
                    name: name,
                    prefix: prefix,
                    value: regex_val,
                    sub_start: 0,
                    sub_count: 0,
                };
                out_count.* += 1;
                continue;
            }

            if (c == '(') {
                const close_p = findMatchingParen(pattern, i) ?? return false;
                const regex_val = pattern[i + 1 .. close_p];
                if (!validateRegExpGroup(regex_val)) return false;
                i = close_p + 1;

                const prefix = if (allow_groups) stealImplicitPrefix(out_parts, out_count, delimiter) else "";
                const mod = parseModifier(pattern, i);
                if (mod != PartModifier.None) i += 1;

                const gname = if (next_num_group.* < NUM_GROUP_NAMES.len) NUM_GROUP_NAMES[next_num_group.*] else "31";
                next_num_group.* += 1;
                has_regexp.* = true;

                if (out_count.* >= out_parts.len) return false;
                out_parts[out_count.*] = PatternPart{
                    kind: PartKind.Regexp,
                    modifier: mod,
                    name: gname,
                    prefix: prefix,
                    value: regex_val,
                    sub_start: 0,
                    sub_count: 0,
                };
                out_count.* += 1;
                continue;
            }

            if (allow_groups && c == '{') {
                const close_b = findMatchingBrace(pattern, i) ?? return false;
                const inner = pattern[i + 1 .. close_b];
                i = close_b + 1;

                const mod = parseModifier(pattern, i);
                if (mod != PartModifier.None) i += 1;

                const sub_start = sub_count.*;
                if (!parsePartSeq(
                    inner,
                    delimiter,
                    false,
                    sub_parts,
                    sub_count,
                    sub_parts,
                    sub_count,
                    next_num_group,
                    has_regexp,
                )) {
                    return false;
                }
                const sub_len = sub_count.* - sub_start;

                if (out_count.* >= out_parts.len) return false;
                out_parts[out_count.*] = PatternPart{
                    kind: PartKind.Group,
                    modifier: mod,
                    name: "",
                    prefix: "",
                    value: "",
                    sub_start: sub_start,
                    sub_count: sub_len,
                };
                out_count.* += 1;
                continue;
            }
        }

        if (!in_fixed) {
            fixed_start = i;
            in_fixed = true;
        }
        i += 1;
    }

    if (in_fixed) {
        if (out_count.* >= out_parts.len) return false;
        out_parts[out_count.*] = PatternPart{
            kind: PartKind.FixedText,
            modifier: PartModifier.None,
            name: "",
            prefix: "",
            value: pattern[fixed_start..pattern.len],
            sub_start: 0,
            sub_count: 0,
        };
        out_count.* += 1;
    }

    return true;
}

/// Compile a single URLPattern component pattern string into a `CompiledComponent`.
pub fn compileComponent(pattern: string, delimiter: u8, ignore_case: bool): CompiledComponent {
    let comp = failCompiled(pattern, delimiter, ignore_case);
    let next_num_group: usize = 0;
    let has_regexp: bool = false;
    if (!parsePartSeq(
        pattern,
        delimiter,
        true,
        comp.parts[0..],
        &comp.part_count,
        comp.sub_parts[0..],
        &comp.sub_part_count,
        &next_num_group,
        &has_regexp,
    )) {
        return comp;
    }
    if (hasDuplicateGroupName(comp.parts[0..], comp.part_count, comp.sub_parts[0..], comp.sub_part_count)) {
        return comp;
    }
    comp.has_regexp_groups = has_regexp;
    comp.ok = true;
    return comp;
}

// ============================================================================
// Pure-CP Backtracking Regex Engine (for `(...)` & `:name(...)` groups)
// ============================================================================

struct RegexCtx {
    input: string,
    ignore_case: bool,
    steps: usize,
    ends: [MAX_REGEX_ENDS]usize,
    end_count: usize,
}

fn addRegexEnd(ctx: *RegexCtx, pos: usize) {
    let i: usize = 0;
    while (i < ctx.end_count) : (i += 1) {
        if (ctx.ends[i] == pos) return;
    }
    if (ctx.end_count < MAX_REGEX_ENDS) {
        ctx.ends[ctx.end_count] = pos;
        ctx.end_count += 1;
    }
}

fn matchEscapeClass(esc: u8, c: u8, ignore_case: bool): bool {
    if (esc == 'd') return upIsDigit(c);
    if (esc == 'D') return !upIsDigit(c);
    if (esc == 'w') return upIsWord(c);
    if (esc == 'W') return !upIsWord(c);
    if (esc == 's') return upIsSpace(c);
    if (esc == 'S') return !upIsSpace(c);
    return charEq(esc, c, ignore_case);
}

fn matchCharClass(cls: string, c: u8, ignore_case: bool): bool {
    if (cls.len == 0) return false;
    let i: usize = 0;
    let negated = false;
    if (cls[0] == '^') {
        negated = true;
        i = 1;
    }
    let matched = false;
    while (i < cls.len) {
        let ch: u8 = cls[i];
        let is_shorthand = false;
        if (ch == '\\' && i + 1 < cls.len) {
            const next = cls[i + 1];
            if (next == 'd' || next == 'D' || next == 'w' || next == 'W' || next == 's' || next == 'S') {
                if (matchEscapeClass(next, c, ignore_case)) matched = true;
                is_shorthand = true;
                i += 2;
            } else {
                ch = next;
                i += 2;
            }
        } else {
            i += 1;
        }
        if (is_shorthand) continue;

        // Check range `a-z`
        if (i + 1 < cls.len && cls[i] == '-') {
            let hi: u8 = cls[i + 1];
            let advance: usize = 2;
            if (hi == '\\' && i + 2 < cls.len) {
                hi = cls[i + 2];
                advance = 3;
            }
            const tc = if (ignore_case) upToLower(c) else c;
            const lo_c = if (ignore_case) upToLower(ch) else ch;
            const hi_c = if (ignore_case) upToLower(hi) else hi;
            if (tc >= lo_c && tc <= hi_c) matched = true;
            i += advance;
        } else {
            if (charEq(ch, c, ignore_case)) matched = true;
        }
    }
    return if (negated) !matched else matched;
}

fn findClassEnd(pat: string, start: usize): usize? {
    let i = start + 1;
    if (i < pat.len && pat[i] == '^') i += 1;
    if (i < pat.len && pat[i] == ']') i += 1;
    while (i < pat.len) : (i += 1) {
        if (pat[i] == '\\') {
            i += 1;
            continue;
        }
        if (pat[i] == ']') return i;
    }
    return null;
}

struct RegexQuant {
    min_rep: usize,
    max_rep: usize,
    next_idx: usize,
    lazy: bool = false,
}

fn finishRegexQuant(pat: string, min_rep: usize, max_rep: usize, next_idx: usize): RegexQuant {
    if (next_idx < pat.len && pat[next_idx] == '?') {
        return RegexQuant{ min_rep: min_rep, max_rep: max_rep, next_idx: next_idx + 1, lazy: true };
    }
    return RegexQuant{ min_rep: min_rep, max_rep: max_rep, next_idx: next_idx, lazy: false };
}

fn parseRegexQuant(pat: string, pos: usize): RegexQuant {
    if (pos >= pat.len) return RegexQuant{ min_rep: 1, max_rep: 1, next_idx: pos };
    const c = pat[pos];
    if (c == '?') return finishRegexQuant(pat, 0, 1, pos + 1);
    if (c == '*') return finishRegexQuant(pat, 0, 1024, pos + 1);
    if (c == '+') return finishRegexQuant(pat, 1, 1024, pos + 1);
    if (c == '{') {
        let i = pos + 1;
        let min_v: usize = 0;
        let has_min = false;
        while (i < pat.len && upIsDigit(pat[i])) : (i += 1) {
            min_v = min_v * 10 + @as(usize, pat[i] - '0');
            has_min = true;
        }
        if (has_min && i < pat.len && pat[i] == '}') {
            return finishRegexQuant(pat, min_v, min_v, i + 1);
        }
        if (has_min && i < pat.len && pat[i] == ',') {
            i += 1;
            if (i < pat.len && pat[i] == '}') {
                return finishRegexQuant(pat, min_v, 1024, i + 1);
            }
            let max_v: usize = 0;
            let has_max = false;
            while (i < pat.len && upIsDigit(pat[i])) : (i += 1) {
                max_v = max_v * 10 + @as(usize, pat[i] - '0');
                has_max = true;
            }
            if (has_max && i < pat.len && pat[i] == '}') {
                return finishRegexQuant(pat, min_v, max_v, i + 1);
            }
        }
    }
    return RegexQuant{ min_rep: 1, max_rep: 1, next_idx: pos };
}

fn matchRegexAtomSingle(pat: string, atom_start: usize, atom_end: usize, ctx: *RegexCtx, inp_pos: usize): usize? {
    if (inp_pos >= ctx.input.len) return null;
    const c = ctx.input[inp_pos];
    const first = pat[atom_start];

    if (first == '.') {
        return inp_pos + 1;
    }
    if (first == '\\' && atom_start + 1 < atom_end) {
        if (matchEscapeClass(pat[atom_start + 1], c, ctx.ignore_case)) {
            return inp_pos + 1;
        }
        return null;
    }
    if (first == '[' && atom_end > atom_start + 1) {
        if (matchCharClass(pat[atom_start + 1 .. atom_end - 1], c, ctx.ignore_case)) {
            return inp_pos + 1;
        }
        return null;
    }
    if (charEq(first, c, ctx.ignore_case)) {
        return inp_pos + 1;
    }
    return null;
}

fn runRegexSeq(pat: string, p_pos: usize, ctx: *RegexCtx, inp_pos: usize) {
    if (ctx.steps >= MAX_REGEX_STEPS) return;
    ctx.steps += 1;

    if (p_pos >= pat.len) {
        addRegexEnd(ctx, inp_pos);
        return;
    }

    // Parse next atom
    let atom_end: usize = p_pos + 1;
    let is_group = false;
    let group_inner: string = "";

    const c = pat[p_pos];
    if (c == '\\') {
        if (p_pos + 1 >= pat.len) return;
        atom_end = p_pos + 2;
    } else if (c == '[') {
        const ce = findClassEnd(pat, p_pos) ?? return;
        atom_end = ce + 1;
    } else if (c == '(') {
        const pe = findMatchingParen(pat, p_pos) ?? return;
        is_group = true;
        if (p_pos + 2 < pe && pat[p_pos + 1] == '?' && pat[p_pos + 2] == ':') {
            group_inner = pat[p_pos + 3 .. pe];
        } else {
            group_inner = pat[p_pos + 1 .. pe];
        }
        atom_end = pe + 1;
    }

    const q = parseRegexQuant(pat, atom_end);
    const next_p = q.next_idx;

    if (!is_group) {
        // Fast path for single-char atoms with quantifier [min_rep..max_rep]
        let positions: [256]usize = [0; 256];
        positions[0] = inp_pos;
        let max_reached: usize = 0;
        let cur = inp_pos;
        while (max_reached < q.max_rep && max_reached + 1 < 256) {
            const nxt = matchRegexAtomSingle(pat, p_pos, atom_end, ctx, cur);
            if (nxt == null) break;
            cur = nxt.?;
            max_reached += 1;
            positions[max_reached] = cur;
        }
        if (max_reached >= q.min_rep) {
            if (q.lazy) {
                let rep = q.min_rep;
                while (rep <= max_reached) : (rep += 1) {
                    runRegexSeq(pat, next_p, ctx, positions[rep]);
                }
            } else {
                // Greedy: try longest match first down to min_rep
                let rep = max_reached;
                while (true) {
                    runRegexSeq(pat, next_p, ctx, positions[rep]);
                    if (rep == q.min_rep) break;
                    rep -= 1;
                }
            }
        }
        return;
    }

    // Group atom `(...)` with quantifier
    runRegexGroupRep(group_inner, pat, next_p, q.min_rep, q.max_rep, 0, q.lazy, ctx, inp_pos);
}

fn runRegexGroupRep(
    inner: string,
    outer_pat: string,
    next_p: usize,
    min_rep: usize,
    max_rep: usize,
    cur_rep: usize,
    lazy: bool,
    ctx: *RegexCtx,
    inp_pos: usize,
) {
    if (ctx.steps >= MAX_REGEX_STEPS) return;

    if (lazy && cur_rep >= min_rep) {
        runRegexSeq(outer_pat, next_p, ctx, inp_pos);
    }

    if (cur_rep < max_rep) {
        let sub_ctx = RegexCtx{
            input: ctx.input,
            ignore_case: ctx.ignore_case,
            steps: 0,
            ends: [0; MAX_REGEX_ENDS],
            end_count: 0,
        };
        runRegexAlt(inner, &sub_ctx, inp_pos);
        ctx.steps += sub_ctx.steps;

        let k: usize = 0;
        while (k < sub_ctx.end_count) : (k += 1) {
            const nxt = sub_ctx.ends[k];
            // Guard against zero-length infinite loop
            if (nxt == inp_pos && cur_rep >= min_rep) continue;
            runRegexGroupRep(inner, outer_pat, next_p, min_rep, max_rep, cur_rep + 1, lazy, ctx, nxt);
        }
    }

    if (!lazy && cur_rep >= min_rep) {
        runRegexSeq(outer_pat, next_p, ctx, inp_pos);
    }
}

fn runRegexAlt(pat: string, ctx: *RegexCtx, inp_pos: usize) {
    // Split `pat` by top-level `|`
    let start: usize = 0;
    let i: usize = 0;
    let p_depth: usize = 0;
    let in_cls = false;
    while (i <= pat.len) : (i += 1) {
        if (i < pat.len) {
            const c = pat[i];
            if (c == '\\') {
                i += 1;
                continue;
            }
            if (in_cls) {
                if (c == ']') in_cls = false;
                continue;
            }
            if (c == '[') {
                in_cls = true;
                continue;
            }
            if (c == '(') {
                p_depth += 1;
                continue;
            }
            if (c == ')' && p_depth > 0) {
                p_depth -= 1;
                continue;
            }
        }
        if (i == pat.len || (p_depth == 0 && !in_cls && pat[i] == '|')) {
            runRegexSeq(pat[start..i], 0, ctx, inp_pos);
            start = i + 1;
        }
    }
}

/// Collect all valid match end positions for `regex` starting at `inp_pos`, sorted descending (greedy).
fn regexCollectEnds(regex: string, input: string, inp_pos: usize, ignore_case: bool, out_ends: []usize): usize {
    let ctx = RegexCtx{
        input: input,
        ignore_case: ignore_case,
        steps: 0,
        ends: [0; MAX_REGEX_ENDS],
        end_count: 0,
    };
    runRegexAlt(regex, &ctx, inp_pos);

    const n = if (ctx.end_count < out_ends.len) ctx.end_count else out_ends.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out_ends[i] = ctx.ends[i];
    }

    // Insertion sort descending (greedy longest-first)
    i = 1;
    while (i < n) : (i += 1) {
        const key = out_ends[i];
        let j = i;
        while (j > 0 && out_ends[j - 1] < key) : (j -= 1) {
            out_ends[j] = out_ends[j - 1];
        }
        out_ends[j] = key;
    }
    return n;
}

// ============================================================================
// URLPattern Component Backtracking Matcher
// ============================================================================

fn matchEscapedLiteral(lit: string, input: string, pos: usize, ignore_case: bool): usize? {
    let li: usize = 0;
    let pi = pos;
    while (li < lit.len) {
        let expected = lit[li];
        if (expected == '\\' && li + 1 < lit.len) {
            expected = lit[li + 1];
            li += 2;
        } else {
            li += 1;
        }
        if (pi >= input.len) return null;
        if (!charEq(expected, input[pi], ignore_case)) return null;
        pi += 1;
    }
    return pi;
}

fn setGroup(res: *URLPatternComponentResult, name: string, value: string?) {
    if (name.len == 0) return;
    let i: usize = 0;
    while (i < res.group_count) : (i += 1) {
        if (upEq(res.groups[i].name, name)) {
            res.groups[i].value = value;
            return;
        }
    }
    if (res.group_count < MAX_GROUPS) {
        res.groups[res.group_count] = URLPatternGroup{ name: name, value: value };
        res.group_count += 1;
    }
}

fn markOptionalGroupsNull(parts: []const PatternPart, res: *URLPatternComponentResult) {
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        if (parts[i].name.len > 0) {
            setGroup(res, parts[i].name, null);
        }
    }
}

fn matchSegmentSingleEnd(input: string, pos: usize, delimiter: u8): usize {
    let end = pos;
    while (end < input.len) : (end += 1) {
        if (delimiter != 0 && input[end] == delimiter) break;
    }
    return end;
}

/// Match `parts[idx..]` against `input[pos..]` (exact full-string match when `require_end == true`).
fn matchParts(
    comp: CompiledComponent,
    parts: []const PatternPart,
    idx: usize,
    input: string,
    pos: usize,
    require_end: bool,
    out_end: *usize,
    res: *URLPatternComponentResult,
): bool {
    if (idx >= parts.len) {
        if (require_end && pos != input.len) return false;
        out_end.* = pos;
        return true;
    }

    const part = parts[idx];
    const saved_group_count = res.group_count;

    // 1. FixedText
    if (part.kind == PartKind.FixedText) {
        const nxt = matchEscapedLiteral(part.value, input, pos, comp.ignore_case) ?? return false;
        return matchParts(comp, parts, idx + 1, input, nxt, require_end, out_end, res);
    }

    // 2. FullWildcard (`*`, `*?`, `*+`, `**`) with optional implicit prefix & modifier
    if (part.kind == PartKind.FullWildcard) {
        const after_prefix = matchEscapedLiteral(part.prefix, input, pos, comp.ignore_case);
        if (after_prefix != null) {
            const val_start = after_prefix.?;
            // Greedy: try from end of input down to val_start
            let end = input.len;
            while (true) {
                res.group_count = saved_group_count;
                setGroup(res, part.name, input[val_start..end]);
                if (matchParts(comp, parts, idx + 1, input, end, require_end, out_end, res)) {
                    return true;
                }
                if (end == val_start) break;
                end -= 1;
            }
        }
        // Optional (`*?`) or ZeroOrMore (`**`): backtrack to 0 matches (group = null)
        if (part.modifier == PartModifier.Optional || part.modifier == PartModifier.ZeroOrMore) {
            res.group_count = saved_group_count;
            setGroup(res, part.name, null);
            if (matchParts(comp, parts, idx + 1, input, pos, require_end, out_end, res)) {
                return true;
            }
        }
        res.group_count = saved_group_count;
        return false;
    }

    // 3. SegmentWildcard (`:name`, `:name?`, `:name+`, `:name*`)
    if (part.kind == PartKind.SegmentWildcard) {
        return matchQuantifiedValue(comp, parts, idx, part, input, pos, require_end, out_end, res);
    }

    // 4. Regexp (`(\d+)`, `:id(\d+)`, with optional `?`, `+`, `*`)
    if (part.kind == PartKind.Regexp) {
        return matchQuantifiedValue(comp, parts, idx, part, input, pos, require_end, out_end, res);
    }

    // 5. Explicit Group (`{...}`, `{...}?`, `{...}+`, `{...}*`)
    if (part.kind == PartKind.Group) {
        const sub = comp.sub_parts[part.sub_start .. part.sub_start + part.sub_count];
        if (part.modifier == PartModifier.None) {
            let sub_end: usize = pos;
            if (!matchParts(comp, sub, 0, input, pos, false, &sub_end, res)) {
                res.group_count = saved_group_count;
                return false;
            }
            if (matchParts(comp, parts, idx + 1, input, sub_end, require_end, out_end, res)) {
                return true;
            }
            res.group_count = saved_group_count;
            return false;
        }
        if (part.modifier == PartModifier.Optional) {
            // Greedy: try 1 match first
            let sub_end: usize = pos;
            if (matchParts(comp, sub, 0, input, pos, false, &sub_end, res)) {
                if (matchParts(comp, parts, idx + 1, input, sub_end, require_end, out_end, res)) {
                    return true;
                }
            }
            // Backtrack: 0 matches
            res.group_count = saved_group_count;
            markOptionalGroupsNull(sub, res);
            if (matchParts(comp, parts, idx + 1, input, pos, require_end, out_end, res)) {
                return true;
            }
            res.group_count = saved_group_count;
            return false;
        }
        // OneOrMore or ZeroOrMore for Group
        const min_rep: usize = if (part.modifier == PartModifier.OneOrMore) 1 else 0;
        return matchGroupRepeat(comp, parts, idx, sub, min_rep, 0, input, pos, require_end, out_end, res);
    }

    return false;
}

fn matchGroupRepeat(
    comp: CompiledComponent,
    parts: []const PatternPart,
    idx: usize,
    sub: []const PatternPart,
    min_rep: usize,
    cur_rep: usize,
    input: string,
    pos: usize,
    require_end: bool,
    out_end: *usize,
    res: *URLPatternComponentResult,
): bool {
    const saved_gc = res.group_count;
    // Greedy: try another repetition first (cap at 64 to stay bounded)
    if (cur_rep < 64) {
        let sub_end: usize = pos;
        if (matchParts(comp, sub, 0, input, pos, false, &sub_end, res)) {
            if (sub_end > pos) {
                if (matchGroupRepeat(comp, parts, idx, sub, min_rep, cur_rep + 1, input, sub_end, require_end, out_end, res)) {
                    return true;
                }
            }
        }
    }
    res.group_count = saved_gc;
    if (cur_rep >= min_rep) {
        if (cur_rep == 0) {
            markOptionalGroupsNull(sub, res);
        }
        if (matchParts(comp, parts, idx + 1, input, pos, require_end, out_end, res)) {
            return true;
        }
    }
    res.group_count = saved_gc;
    return false;
}

/// Match a `SegmentWildcard` or `Regexp` part with optional prefix and modifier (`None`, `?`, `+`, `*`).
fn matchQuantifiedValue(
    comp: CompiledComponent,
    parts: []const PatternPart,
    idx: usize,
    part: PatternPart,
    input: string,
    pos: usize,
    require_end: bool,
    out_end: *usize,
    res: *URLPatternComponentResult,
): bool {
    const saved_gc = res.group_count;

    // Try matching >= 1 occurrence (prefix + 1 or more items)
    const after_prefix = matchEscapedLiteral(part.prefix, input, pos, comp.ignore_case);
    if (after_prefix != null) {
        const val_start = after_prefix.?;
        if (part.modifier == PartModifier.None || part.modifier == PartModifier.Optional) {
            // Single occurrence
            if (matchSingleValueAndContinue(comp, parts, idx, part, input, val_start, require_end, out_end, res)) {
                return true;
            }
        } else {
            // OneOrMore (`+`) or ZeroOrMore (`*`): 1 or more occurrences joined by delimiter (or prefix)
            const sep = if (part.prefix.len > 0) part.prefix else delimSlice(comp.delimiter);
            if (matchRepeatedValues(comp, parts, idx, part, sep, input, val_start, val_start, 0, require_end, out_end, res)) {
                return true;
            }
        }
    }

    // If Optional (`?`) or ZeroOrMore (`*`), backtrack to 0 occurrences
    if (part.modifier == PartModifier.Optional || part.modifier == PartModifier.ZeroOrMore) {
        res.group_count = saved_gc;
        setGroup(res, part.name, null);
        if (matchParts(comp, parts, idx + 1, input, pos, require_end, out_end, res)) {
            return true;
        }
    }

    res.group_count = saved_gc;
    return false;
}

fn matchSingleValueAndContinue(
    comp: CompiledComponent,
    parts: []const PatternPart,
    idx: usize,
    part: PatternPart,
    input: string,
    val_start: usize,
    require_end: bool,
    out_end: *usize,
    res: *URLPatternComponentResult,
): bool {
    const saved_gc = res.group_count;

    if (part.kind == PartKind.SegmentWildcard) {
        const max_end = matchSegmentSingleEnd(input, val_start, comp.delimiter);
        if (max_end <= val_start) return false;
        let end = max_end;
        while (end > val_start) : (end -= 1) {
            res.group_count = saved_gc;
            setGroup(res, part.name, input[val_start..end]);
            if (matchParts(comp, parts, idx + 1, input, end, require_end, out_end, res)) {
                return true;
            }
        }
        res.group_count = saved_gc;
        return false;
    }

    // Regexp
    let ends: [MAX_REGEX_ENDS]usize = [0; MAX_REGEX_ENDS];
    const n = regexCollectEnds(part.value, input, val_start, comp.ignore_case, ends[0..]);
    let k: usize = 0;
    while (k < n) : (k += 1) {
        res.group_count = saved_gc;
        setGroup(res, part.name, input[val_start..ends[k]]);
        if (matchParts(comp, parts, idx + 1, input, ends[k], require_end, out_end, res)) {
            return true;
        }
    }
    res.group_count = saved_gc;
    return false;
}

fn matchRepeatedValues(
    comp: CompiledComponent,
    parts: []const PatternPart,
    idx: usize,
    part: PatternPart,
    sep: string,
    input: string,
    capture_start: usize,
    cur_pos: usize,
    count: usize,
    require_end: bool,
    out_end: *usize,
    res: *URLPatternComponentResult,
): bool {
    const saved_gc = res.group_count;

    // Collect candidate ends for ONE item starting at `cur_pos`
    let ends: [MAX_REGEX_ENDS]usize = [0; MAX_REGEX_ENDS];
    let n: usize = 0;

    if (part.kind == PartKind.SegmentWildcard) {
        const max_end = matchSegmentSingleEnd(input, cur_pos, comp.delimiter);
        if (max_end > cur_pos) {
            // Try longest segment first, then shorter if needed
            let e = max_end;
            while (e > cur_pos && n < MAX_REGEX_ENDS) : (e -= 1) {
                ends[n] = e;
                n += 1;
            }
        }
    } else {
        n = regexCollectEnds(part.value, input, cur_pos, comp.ignore_case, ends[0..]);
    }

    let k: usize = 0;
    while (k < n) : (k += 1) {
        const item_end = ends[k];
        // Greedy: try consuming another separator + item first
        if (count < 64 && item_end > cur_pos) {
            const after_sep = matchEscapedLiteral(sep, input, item_end, comp.ignore_case);
            if (after_sep != null) {
                if (matchRepeatedValues(comp, parts, idx, part, sep, input, capture_start, after_sep.?, count + 1, require_end, out_end, res)) {
                    return true;
                }
            }
        }
        // Or finish repetition here (since we have matched at least 1 item)
        res.group_count = saved_gc;
        setGroup(res, part.name, input[capture_start..item_end]);
        if (matchParts(comp, parts, idx + 1, input, item_end, require_end, out_end, res)) {
            return true;
        }
    }

    res.group_count = saved_gc;
    return false;
}

/// Execute a compiled component against `input`. Returns `URLPatternComponentResult` on match, or `null`.
pub fn execComponent(comp: CompiledComponent, input: string): URLPatternComponentResult? {
    if (!comp.ok) return null;
    let res = URLPatternComponentResult.empty(input);
    let end_pos: usize = 0;
    if (!matchParts(comp, comp.parts[0..comp.part_count], 0, input, 0, true, &end_pos, &res)) {
        return null;
    }
    return res;
}
