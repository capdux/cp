// lib/css/stylo/selector_matcher.cp
// Servo Stylo-inspired DOM-agnostic CSS4 Selector Parser, Cache & Matcher
// Zero external dependencies, zero heap allocation, Pure CP

import {
    ElementHandle,
    NULL_ELEMENT,
    AncestorBloomFilter,
    ElementView,
} from "./element_view.cp";

pub enum SelectorCombinator: u8 {
    None = 0,
    Descendant = 1,
    Child = 2,
    NextSibling = 3,
    SubsequentSibling = 4,
}

pub enum PseudoElementKind: u8 {
    None = 0,
    Before = 1,
    After = 2,
    Marker = 3,
    FirstLine = 4,
    FirstLetter = 5,
    Other = 6,
}

pub struct SelectorMatchResult {
    matched: bool = false,
    specificity: u32 = 0,
}

pub struct CompoundSegment {
    text: []const u8 = "",
    combinator: SelectorCombinator = .None,
}

struct NthFormula {
    a: i32 = 0,
    b: i32 = 0,
    valid: bool = false,
}

struct NthOfParts {
    formula: []const u8 = "",
    of_sel: []const u8 = "",
}

const MAX_COMPOUNDS: usize = 32;
const MAX_CACHED_COMPOUNDS: usize = 16;
pub const MAX_SELECTORS_PER_LIST: usize = 12;
const MAX_MATCH_DEPTH: usize = 16;
pub const SELECTOR_CACHE_CAP: usize = 64;
pub const SELECTOR_CACHE_MAX_KEY: usize = 256;

pub struct ParsedSelector {
    segments: [MAX_CACHED_COMPOUNDS]CompoundSegment = [CompoundSegment{}; MAX_CACHED_COMPOUNDS],
    segment_count: usize = 0,
    specificity: u32 = 0,
    pseudo_element: PseudoElementKind = .None,
    overflow: bool = false,
}

pub struct ParsedSelectorList {
    selectors: [MAX_SELECTORS_PER_LIST]ParsedSelector = [ParsedSelector{}; MAX_SELECTORS_PER_LIST],
    count: usize = 0,
    max_specificity: u32 = 0,
    overflow: bool = false,

    static fn parse(selector_list: []const u8): ParsedSelectorList {
        return sm_parseSelectorList(selector_list);
    }
}

pub struct SelectorCacheSlot {
    occupied: bool = false,
    ref_bit: bool = false,
    pin_count: u32 = 0,
    key_hash: u64 = 0,
    key_len: usize = 0,
    key_buf: [SELECTOR_CACHE_MAX_KEY]u8 = [0; SELECTOR_CACHE_MAX_KEY],
    parsed: ParsedSelectorList = ParsedSelectorList{},
}

/// Zero-allocation 64-slot Clock LRU cache for parsed CSS selector ASTs.
pub struct SelectorClockCache {
    slots: [SELECTOR_CACHE_CAP]SelectorCacheSlot = [SelectorCacheSlot{}; SELECTOR_CACHE_CAP],
    hand: usize = 0,

    static fn hashKey(key: []const u8): u64 {
        let h: u64 = (@as(u64, 0xcbf29ce4) << 32) | @as(u64, 0x84222325);
        let i: usize = 0;
        while (i < key.len) : (i += 1) {
            h ^= @as(u64, key[i]);
            h *%= 1099511628211;
        }
        return h;
    }

    fn acquire(*_, key: []const u8): usize? {
        if (key.len > SELECTOR_CACHE_MAX_KEY) return null;
        const h = SelectorClockCache.hashKey(key);

        let i: usize = 0;
        while (i < SELECTOR_CACHE_CAP) : (i += 1) {
            if (_.slots[i].occupied && _.slots[i].key_hash == h && _.slots[i].key_len == key.len) {
                if (std.mem.eql(u8, _.slots[i].key_buf[0..key.len], key)) {
                    _.slots[i].ref_bit = true;
                    _.slots[i].pin_count += 1;
                    return i;
                }
            }
        }

        let steps: usize = 0;
        while (steps < SELECTOR_CACHE_CAP * 2) : (steps += 1) {
            const idx = _.hand;
            _.hand = (_.hand + 1) % SELECTOR_CACHE_CAP;
            if (!_.slots[idx].occupied) {
                _.slots[idx].occupied = true;
                _.slots[idx].ref_bit = true;
                _.slots[idx].pin_count = 1;
                _.slots[idx].key_hash = h;
                _.slots[idx].key_len = key.len;
                if (key.len > 0) {
                    @memcpy(_.slots[idx].key_buf[0..key.len], key);
                }
                _.slots[idx].parsed = sm_parseSelectorList(_.slots[idx].key_buf[0..key.len]);
                return idx;
            }
            if (_.slots[idx].pin_count > 0) continue;
            if (_.slots[idx].ref_bit) {
                _.slots[idx].ref_bit = false;
                continue;
            }
            _.slots[idx].ref_bit = true;
            _.slots[idx].pin_count = 1;
            _.slots[idx].key_hash = h;
            _.slots[idx].key_len = key.len;
            if (key.len > 0) {
                @memcpy(_.slots[idx].key_buf[0..key.len], key);
            }
            _.slots[idx].parsed = sm_parseSelectorList(_.slots[idx].key_buf[0..key.len]);
            return idx;
        }

        return null;
    }

    fn releasePin(*_, idx: usize) {
        if (idx < SELECTOR_CACHE_CAP && _.slots[idx].pin_count > 0) {
            _.slots[idx].pin_count -= 1;
        }
    }

    fn clear(*_) {
        let i: usize = 0;
        while (i < SELECTOR_CACHE_CAP) : (i += 1) {
            if (_.slots[i].pin_count == 0) {
                _.slots[i].occupied = false;
                _.slots[i].ref_bit = false;
                _.slots[i].key_len = 0;
                _.slots[i].key_hash = 0;
            }
        }
        _.hand = 0;
    }
}

@tls let g_selector_cache: SelectorClockCache = SelectorClockCache{};

// ============================================================================
// Internal ASCII & String Helpers (prefixed sm_)
// ============================================================================

fn sm_isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

fn sm_toLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn sm_trim(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && sm_isSpace(s[start])) : (start += 1) {}
    while (end > start && sm_isSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn sm_eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (sm_toLower(a[i]) != sm_toLower(b[i])) return false;
    }
    return true;
}

fn sm_eqlCase(a: []const u8, b: []const u8, ci: bool): bool {
    if (ci) return sm_eqlIgnoreCase(a, b);
    return std.mem.eql(u8, a, b);
}

fn sm_startsWithCase(haystack: []const u8, needle: []const u8, ci: bool): bool {
    if (needle.len > haystack.len) return false;
    return sm_eqlCase(haystack[0..needle.len], needle, ci);
}

fn sm_endsWithCase(haystack: []const u8, needle: []const u8, ci: bool): bool {
    if (needle.len > haystack.len) return false;
    return sm_eqlCase(haystack[haystack.len - needle.len .. haystack.len], needle, ci);
}

fn sm_containsCase(haystack: []const u8, needle: []const u8, ci: bool): bool {
    if (needle.len == 0) return false;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (sm_eqlCase(haystack[i .. i + needle.len], needle, ci)) return true;
    }
    return false;
}

fn sm_isIdentChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '-' || c == '_' || c >= 0x80;
}

fn sm_scanIdent(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len) : (i += 1) {
        if (s[i] == '\\' && i + 1 < s.len) {
            i += 1;
            continue;
        }
        if (!sm_isIdentChar(s[i])) break;
    }
    return i;
}

fn sm_findMatchingDelim(s: []const u8, open_pos: usize, open_ch: u8, close_ch: u8): usize {
    let depth: i32 = 0;
    let in_quote: u8 = 0;
    let i = open_pos;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (in_quote != 0) {
            if (c == '\\' && i + 1 < s.len) {
                i += 1;
            } else if (c == in_quote) {
                in_quote = 0;
            }
            continue;
        }
        if (c == '"' || c == '\'') {
            in_quote = c;
            continue;
        }
        if (c == open_ch) {
            depth += 1;
        } else if (c == close_ch) {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return s.len;
}

fn sm_packSpec(ids_in: u32, classes_in: u32, elems_in: u32): u32 {
    const ids: u32 = if (ids_in > 255) 255 else ids_in;
    const cls: u32 = if (classes_in > 255) 255 else classes_in;
    const els: u32 = if (elems_in > 255) 255 else elems_in;
    return (ids << 16) | (cls << 8) | els;
}

fn sm_addSpec(a: u32, b: u32): u32 {
    const ids = ((a >> 16) & 0xFF) + ((b >> 16) & 0xFF);
    const cls = ((a >> 8) & 0xFF) + ((b >> 8) & 0xFF);
    const els = (a & 0xFF) + (b & 0xFF);
    return sm_packSpec(ids, cls, els);
}

// ============================================================================
// DOM Element Navigation Helpers (skipping non-element nodes)
// ============================================================================

fn sm_prevElementSibling(view: *const ElementView, el: ElementHandle): ElementHandle {
    let cur = view.prevSiblingOf(el);
    while (cur != NULL_ELEMENT) {
        if (view.isElement(cur)) return cur;
        cur = view.prevSiblingOf(cur);
    }
    return NULL_ELEMENT;
}

fn sm_nextElementSibling(view: *const ElementView, el: ElementHandle): ElementHandle {
    let cur = view.nextSiblingOf(el);
    while (cur != NULL_ELEMENT) {
        if (view.isElement(cur)) return cur;
        cur = view.nextSiblingOf(cur);
    }
    return NULL_ELEMENT;
}

fn sm_childIndex1Based(view: *const ElementView, el: ElementHandle): i32 {
    let idx: i32 = 1;
    let cur = sm_prevElementSibling(view, el);
    while (cur != NULL_ELEMENT) {
        idx += 1;
        cur = sm_prevElementSibling(view, cur);
    }
    return idx;
}

fn sm_childLastIndex1Based(view: *const ElementView, el: ElementHandle): i32 {
    let idx: i32 = 1;
    let cur = sm_nextElementSibling(view, el);
    while (cur != NULL_ELEMENT) {
        idx += 1;
        cur = sm_nextElementSibling(view, cur);
    }
    return idx;
}

fn sm_firstOfType(view: *const ElementView, el: ElementHandle): bool {
    const tag = view.tagName(el);
    let cur = sm_prevElementSibling(view, el);
    while (cur != NULL_ELEMENT) {
        if (sm_eqlIgnoreCase(view.tagName(cur), tag)) return false;
        cur = sm_prevElementSibling(view, cur);
    }
    return true;
}

fn sm_lastOfType(view: *const ElementView, el: ElementHandle): bool {
    const tag = view.tagName(el);
    let cur = sm_nextElementSibling(view, el);
    while (cur != NULL_ELEMENT) {
        if (sm_eqlIgnoreCase(view.tagName(cur), tag)) return false;
        cur = sm_nextElementSibling(view, cur);
    }
    return true;
}

fn sm_ofTypeIndex1Based(view: *const ElementView, el: ElementHandle): i32 {
    const tag = view.tagName(el);
    let idx: i32 = 1;
    let cur = sm_prevElementSibling(view, el);
    while (cur != NULL_ELEMENT) {
        if (sm_eqlIgnoreCase(view.tagName(cur), tag)) idx += 1;
        cur = sm_prevElementSibling(view, cur);
    }
    return idx;
}

fn sm_ofTypeLastIndex1Based(view: *const ElementView, el: ElementHandle): i32 {
    const tag = view.tagName(el);
    let idx: i32 = 1;
    let cur = sm_nextElementSibling(view, el);
    while (cur != NULL_ELEMENT) {
        if (sm_eqlIgnoreCase(view.tagName(cur), tag)) idx += 1;
        cur = sm_nextElementSibling(view, cur);
    }
    return idx;
}

fn sm_splitNthOf(raw: []const u8): NthOfParts {
    const s = sm_trim(raw);
    let paren_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let in_q: u8 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (in_q != 0) {
            if (ch == '\\' && i + 1 < s.len) {
                i += 1;
            } else if (ch == in_q) {
                in_q = 0;
            }
            continue;
        }
        if (ch == '"' || ch == '\'') {
            in_q = ch;
            continue;
        }
        if (ch == '(') {
            paren_depth += 1;
            continue;
        }
        if (ch == ')' && paren_depth > 0) {
            paren_depth -= 1;
            continue;
        }
        if (ch == '[') {
            bracket_depth += 1;
            continue;
        }
        if (ch == ']' && bracket_depth > 0) {
            bracket_depth -= 1;
            continue;
        }
        if (paren_depth == 0 && bracket_depth == 0 && i > 0 && sm_isSpace(ch)) {
            let k = i;
            while (k < s.len && sm_isSpace(s[k])) : (k += 1) {}
            if (k + 2 < s.len &&
                (s[k] == 'o' || s[k] == 'O') &&
                (s[k + 1] == 'f' || s[k + 1] == 'F') &&
                sm_isSpace(s[k + 2]))
            {
                return NthOfParts{
                    formula: sm_trim(s[0..i]),
                    of_sel: sm_trim(s[k + 2 .. s.len]),
                };
            }
        }
    }
    return NthOfParts{ formula: s, of_sel: "" };
}

// ============================================================================
// :nth-child(An+B) Parser & Evaluator
// ============================================================================

fn sm_parseSignedInt(raw: []const u8): i32? {
    const s = sm_trim(raw);
    if (s.len == 0) return null;
    let i: usize = 0;
    let sign: i32 = 1;
    if (s[0] == '+') {
        i = 1;
    } else if (s[0] == '-') {
        sign = -1;
        i = 1;
    }
    while (i < s.len && sm_isSpace(s[i])) : (i += 1) {}
    if (i >= s.len) return null;
    let acc: i32 = 0;
    let has_digit = false;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c >= '0' && c <= '9') {
            acc = acc * 10 + @as(i32, c - '0');
            has_digit = true;
        } else {
            return null;
        }
    }
    if (!has_digit) return null;
    return sign * acc;
}

fn sm_parseNthFormula(raw: []const u8): NthFormula {
    const s = sm_trim(raw);
    if (s.len == 0) return NthFormula{};
    if (sm_eqlIgnoreCase(s, "odd")) {
        return NthFormula{ a: 2, b: 1, valid: true };
    }
    if (sm_eqlIgnoreCase(s, "even")) {
        return NthFormula{ a: 2, b: 0, valid: true };
    }

    // Search for 'n' or 'N'
    let n_pos: usize = s.len;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == 'n' || s[i] == 'N') {
            n_pos = i;
            break;
        }
    }

    if (n_pos == s.len) {
        if (b_val := sm_parseSignedInt(s)) {
            return NthFormula{ a: 0, b: b_val, valid: true };
        }
        return NthFormula{};
    }

    const before = sm_trim(s[0..n_pos]);
    let a_val: i32 = 1;
    if (before.len == 0 || std.mem.eql(u8, before, "+")) {
        a_val = 1;
    } else if (std.mem.eql(u8, before, "-")) {
        a_val = -1;
    } else {
        if (parsed_a := sm_parseSignedInt(before)) {
            a_val = parsed_a;
        } else {
            return NthFormula{};
        }
    }

    const after = sm_trim(s[n_pos + 1 .. s.len]);
    let b_val: i32 = 0;
    if (after.len > 0) {
        if (parsed_b := sm_parseSignedInt(after)) {
            b_val = parsed_b;
        } else {
            return NthFormula{};
        }
    }
    return NthFormula{ a: a_val, b: b_val, valid: true };
}

fn sm_matchNth(index1: i32, f: NthFormula): bool {
    if (!f.valid) return false;
    if (f.a == 0) return index1 == f.b;
    const diff = index1 - f.b;
    if (f.a > 0) {
        return diff >= 0 && @rem(diff, f.a) == 0;
    }
    return diff <= 0 && @rem(-diff, -f.a) == 0;
}

// ============================================================================
// Attribute Selector Matcher: [attr], [attr=val], ~=, |=, ^=, $=, *=, i/s flag
// ============================================================================

fn sm_matchAttrSelector(view: *const ElementView, el: ElementHandle, inner_raw: []const u8): bool {
    const inner = sm_trim(inner_raw);
    if (inner.len == 0) return false;

    let i: usize = 0;
    const name_end = sm_scanIdent(inner, i);
    if (name_end == 0) return false;
    const attr_name = inner[0..name_end];
    i = name_end;
    while (i < inner.len && sm_isSpace(inner[i])) : (i += 1) {}

    const attr_opt = view.attr(el, attr_name);
    if (i >= inner.len) {
        // Presence test: [attr]
        return attr_opt != null;
    }
    let actual_val: []const u8 = "";
    if (v := attr_opt) {
        actual_val = v;
    } else {
        return false;
    }

    // Operator: =, ~=, |=, ^=, $=, *=
    let op: u8 = '=';
    if (inner[i] == '=') {
        op = '=';
        i += 1;
    } else if (i + 1 < inner.len && inner[i + 1] == '=') {
        op = inner[i];
        if (op != '~' && op != '|' && op != '^' && op != '$' && op != '*') return false;
        i += 2;
    } else {
        return false;
    }

    while (i < inner.len && sm_isSpace(inner[i])) : (i += 1) {}
    if (i >= inner.len) return false;

    // Value (quoted or unquoted)
    let expected: []const u8 = "";
    let unesc_buf: [512]u8 = [0; 512];
    if (inner[i] == '"' || inner[i] == '\'') {
        const q = inner[i];
        i += 1;
        const val_start = i;
        let has_escape = false;
        while (i < inner.len && inner[i] != q) : (i += 1) {
            if (inner[i] == '\\' && i + 1 < inner.len) {
                has_escape = true;
                i += 1;
            }
        }
        const raw_val = inner[val_start..i];
        if (i < inner.len && inner[i] == q) i += 1;
        if (has_escape) {
            let ui: usize = 0;
            let ulen: usize = 0;
            while (ui < raw_val.len && ulen < unesc_buf.len) : (ui += 1) {
                if (raw_val[ui] == '\\' && ui + 1 < raw_val.len) {
                    ui += 1;
                }
                unesc_buf[ulen] = raw_val[ui];
                ulen += 1;
            }
            expected = unesc_buf[0..ulen];
        } else {
            expected = raw_val;
        }
    } else {
        const val_start = i;
        while (i < inner.len && !sm_isSpace(inner[i])) : (i += 1) {}
        expected = inner[val_start..i];
    }

    // Optional case-sensitivity flag (i / I = ASCII case-insensitive, s / S = case-sensitive)
    while (i < inner.len && sm_isSpace(inner[i])) : (i += 1) {}
    let ci = false;
    if (i < inner.len) {
        if (inner[i] == 'i' || inner[i] == 'I') {
            ci = true;
            i += 1;
        } else if (inner[i] == 's' || inner[i] == 'S') {
            ci = false;
            i += 1;
        } else {
            return false;
        }
        while (i < inner.len && sm_isSpace(inner[i])) : (i += 1) {}
        if (i < inner.len) return false;
    }

    if (op == '=') {
        return sm_eqlCase(actual_val, expected, ci);
    }
    if (op == '~') {
        // Space-separated word match
        if (expected.len == 0) return false;
        let k: usize = 0;
        while (k < actual_val.len) {
            while (k < actual_val.len && sm_isSpace(actual_val[k])) : (k += 1) {}
            const ws = k;
            while (k < actual_val.len && !sm_isSpace(actual_val[k])) : (k += 1) {}
            if (k > ws && sm_eqlCase(actual_val[ws..k], expected, ci)) return true;
        }
        return false;
    }
    if (op == '|') {
        if (sm_eqlCase(actual_val, expected, ci)) return true;
        if (actual_val.len > expected.len &&
            actual_val[expected.len] == '-' &&
            sm_eqlCase(actual_val[0..expected.len], expected, ci))
        {
            return true;
        }
        return false;
    }
    if (op == '^') {
        if (expected.len == 0) return false;
        return sm_startsWithCase(actual_val, expected, ci);
    }
    if (op == '$') {
        if (expected.len == 0) return false;
        return sm_endsWithCase(actual_val, expected, ci);
    }
    if (op == '*') {
        return sm_containsCase(actual_val, expected, ci);
    }
    return false;
}

// ============================================================================
// Compound Selector Splitting, Bloom Pruning, Specificity & Matching
// ============================================================================

fn sm_splitComplexSelector(raw: []const u8, out: []CompoundSegment): usize {
    const s = sm_trim(raw);
    if (s.len == 0) return 0;

    let count: usize = 0;
    let i: usize = 0;
    let seg_start: usize = 0;
    let paren_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let in_quote: u8 = 0;

    while (i < s.len) {
        const c = s[i];
        if (in_quote != 0) {
            if (c == '\\' && i + 1 < s.len) {
                i += 2;
                continue;
            }
            if (c == in_quote) in_quote = 0;
            i += 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            in_quote = c;
            i += 1;
            continue;
        }
        if (c == '(') {
            paren_depth += 1;
            i += 1;
            continue;
        }
        if (c == ')') {
            if (paren_depth > 0) paren_depth -= 1;
            i += 1;
            continue;
        }
        if (c == '[') {
            bracket_depth += 1;
            i += 1;
            continue;
        }
        if (c == ']') {
            if (bracket_depth > 0) bracket_depth -= 1;
            i += 1;
            continue;
        }

        if (paren_depth == 0 && bracket_depth == 0) {
            if (sm_isSpace(c) || c == '>' || c == '+' || c == '~') {
                const seg = sm_trim(s[seg_start..i]);
                let comb: SelectorCombinator = .Descendant;
                while (i < s.len && sm_isSpace(s[i])) : (i += 1) {}
                if (i < s.len) {
                    if (s[i] == '>') {
                        comb = .Child;
                        i += 1;
                    } else if (s[i] == '+') {
                        comb = .NextSibling;
                        i += 1;
                    } else if (s[i] == '~') {
                        comb = .SubsequentSibling;
                        i += 1;
                    }
                }
                while (i < s.len && sm_isSpace(s[i])) : (i += 1) {}
                if (seg.len > 0) {
                    if (count >= out.len) return 0;
                    out[count] = CompoundSegment{ text: seg, combinator: comb };
                    count += 1;
                }
                seg_start = i;
                continue;
            }
        }
        i += 1;
    }

    if (seg_start < s.len) {
        const last = sm_trim(s[seg_start..s.len]);
        if (last.len > 0) {
            if (count >= out.len) return 0;
            out[count] = CompoundSegment{ text: last, combinator: .None };
            count += 1;
        }
    }
    return count;
}

/// O(1) AncestorBloomFilter pruning check for a single ancestor compound selector.
/// Returns false ONLY when guaranteed that no ancestor in `bloom` can match.
fn sm_compoundPassesBloom(compound: []const u8, bloom: *const AncestorBloomFilter): bool {
    let i: usize = 0;
    const n = compound.len;
    while (i < n) {
        const c = compound[i];
        if (c == '*') {
            i += 1;
            continue;
        }
        if (c == '#') {
            i += 1;
            const end = sm_scanIdent(compound, i);
            if (end > i) {
                if (!bloom.mightContainId(compound[i..end])) return false;
            }
            i = end;
            continue;
        }
        if (c == '.') {
            i += 1;
            const end = sm_scanIdent(compound, i);
            if (end > i) {
                if (!bloom.mightContainClass(compound[i..end])) return false;
            }
            i = end;
            continue;
        }
        if (c == '[') {
            const close = sm_findMatchingDelim(compound, i, '[', ']');
            i = if (close < n) close + 1 else n;
            continue;
        }
        if (c == ':') {
            i += 1;
            if (i < n && compound[i] == ':') i += 1;
            const end = sm_scanIdent(compound, i);
            i = end;
            if (i < n && compound[i] == '(') {
                const close = sm_findMatchingDelim(compound, i, '(', ')');
                i = if (close < n) close + 1 else n;
            }
            continue;
        }
        if (sm_isIdentChar(c)) {
            const end = sm_scanIdent(compound, i);
            if (end > i) {
                if (!bloom.mightContainTag(compound[i..end])) return false;
            }
            i = end;
            continue;
        }
        i += 1;
    }
    return true;
}

fn sm_computeListMaxSpecificity(list_raw: []const u8, depth: usize): u32 {
    if (depth >= MAX_MATCH_DEPTH) return 0;
    let max_spec: u32 = 0;
    let start: usize = 0;
    let i: usize = 0;
    let p_depth: i32 = 0;
    let b_depth: i32 = 0;
    let in_q: u8 = 0;

    while (i <= list_raw.len) : (i += 1) {
        let is_sep = (i == list_raw.len);
        if (!is_sep) {
            const c = list_raw[i];
            if (in_q != 0) {
                if (c == '\\' && i + 1 < list_raw.len) {
                    i += 1;
                } else if (c == in_q) {
                    in_q = 0;
                }
                continue;
            }
            if (c == '"' || c == '\'') {
                in_q = c;
            } else if (c == '(') {
                p_depth += 1;
            } else if (c == ')') {
                if (p_depth > 0) p_depth -= 1;
            } else if (c == '[') {
                b_depth += 1;
            } else if (c == ']') {
                if (b_depth > 0) b_depth -= 1;
            } else if (c == ',' && p_depth == 0 && b_depth == 0) {
                is_sep = true;
            }
        }
        if (is_sep) {
            let part = sm_trim(list_raw[start..i]);
            if (part.len > 0 && (part[0] == '>' || part[0] == '+' || part[0] == '~')) {
                part = sm_trim(part[1..part.len]);
            }
            if (part.len > 0) {
                const sp = sm_computeSingleSpecificity(part, depth + 1);
                if (sp > max_spec) max_spec = sp;
            }
            start = i + 1;
        }
    }
    return max_spec;
}

fn sm_computeCompoundSpecificity(compound: []const u8, depth: usize): u32 {
    let ids: u32 = 0;
    let cls: u32 = 0;
    let els: u32 = 0;
    let extra: u32 = 0;
    let i: usize = 0;
    const n = compound.len;

    while (i < n) {
        const c = compound[i];
        if (c == '*') {
            i += 1;
            continue;
        }
        if (c == '#') {
            i += 1;
            const end = sm_scanIdent(compound, i);
            if (end > i) ids += 1;
            i = end;
            continue;
        }
        if (c == '.') {
            i += 1;
            const end = sm_scanIdent(compound, i);
            if (end > i) cls += 1;
            i = end;
            continue;
        }
        if (c == '[') {
            const close = sm_findMatchingDelim(compound, i, '[', ']');
            cls += 1;
            i = if (close < n) close + 1 else n;
            continue;
        }
        if (c == ':') {
            let is_pseudo_el = false;
            i += 1;
            if (i < n && compound[i] == ':') {
                is_pseudo_el = true;
                i += 1;
            }
            const name_end = sm_scanIdent(compound, i);
            const pname = compound[i..name_end];
            i = name_end;
            let arg: []const u8 = "";
            if (i < n && compound[i] == '(') {
                const close = sm_findMatchingDelim(compound, i, '(', ')');
                if (close < n) {
                    arg = compound[i + 1 .. close];
                    i = close + 1;
                } else {
                    i = n;
                }
            }
            if (is_pseudo_el) {
                els += 1;
            } else if (sm_eqlIgnoreCase(pname, "before") ||
                sm_eqlIgnoreCase(pname, "after") ||
                sm_eqlIgnoreCase(pname, "first-line") ||
                sm_eqlIgnoreCase(pname, "first-letter"))
            {
                els += 1;
            } else if (sm_eqlIgnoreCase(pname, "where")) {
                // :where() always has 0 specificity
            } else if (sm_eqlIgnoreCase(pname, "is") ||
                sm_eqlIgnoreCase(pname, "matches") ||
                sm_eqlIgnoreCase(pname, "not") ||
                sm_eqlIgnoreCase(pname, "has"))
            {
                extra = sm_addSpec(extra, sm_computeListMaxSpecificity(arg, depth + 1));
            } else if (sm_eqlIgnoreCase(pname, "nth-child") || sm_eqlIgnoreCase(pname, "nth-last-child")) {
                cls += 1;
                const parts = sm_splitNthOf(arg);
                if (parts.of_sel.len > 0) {
                    extra = sm_addSpec(extra, sm_computeListMaxSpecificity(parts.of_sel, depth + 1));
                }
            } else if (pname.len > 0) {
                cls += 1;
            }
            continue;
        }
        if (sm_isIdentChar(c)) {
            const end = sm_scanIdent(compound, i);
            if (end > i) els += 1;
            i = end;
            continue;
        }
        i += 1;
    }

    return sm_addSpec(sm_packSpec(ids, cls, els), extra);
}

fn sm_computeSingleSpecificity(selector_text: []const u8, depth: usize): u32 {
    if (depth >= MAX_MATCH_DEPTH) return 0;
    let segs: [MAX_COMPOUNDS]CompoundSegment = [CompoundSegment{}; MAX_COMPOUNDS];
    const count = sm_splitComplexSelector(selector_text, segs[0..]);
    let total: u32 = 0;
    let k: usize = 0;
    while (k < count) : (k += 1) {
        total = sm_addSpec(total, sm_computeCompoundSpecificity(segs[k].text, depth));
    }
    return total;
}

fn sm_parsePseudoElementKind(pname: []const u8): PseudoElementKind {
    if (sm_eqlIgnoreCase(pname, "before")) return .Before;
    if (sm_eqlIgnoreCase(pname, "after")) return .After;
    if (sm_eqlIgnoreCase(pname, "marker")) return .Marker;
    if (sm_eqlIgnoreCase(pname, "first-line")) return .FirstLine;
    if (sm_eqlIgnoreCase(pname, "first-letter")) return .FirstLetter;
    return .Other;
}

fn sm_extractCompoundPseudoElement(compound: []const u8): PseudoElementKind {
    let i: usize = 0;
    const n = compound.len;
    while (i < n) {
        const c = compound[i];
        if (c == '[') {
            const close = sm_findMatchingDelim(compound, i, '[', ']');
            i = if (close < n) close + 1 else n;
            continue;
        }
        if (c == ':') {
            let is_double = false;
            i += 1;
            if (i < n && compound[i] == ':') {
                is_double = true;
                i += 1;
            }
            const name_end = sm_scanIdent(compound, i);
            const pname = compound[i..name_end];
            i = name_end;
            if (i < n && compound[i] == '(') {
                const close = sm_findMatchingDelim(compound, i, '(', ')');
                i = if (close < n) close + 1 else n;
            }
            if (is_double) {
                return sm_parsePseudoElementKind(pname);
            }
            if (sm_eqlIgnoreCase(pname, "before")) return .Before;
            if (sm_eqlIgnoreCase(pname, "after")) return .After;
            if (sm_eqlIgnoreCase(pname, "first-line")) return .FirstLine;
            if (sm_eqlIgnoreCase(pname, "first-letter")) return .FirstLetter;
            continue;
        }
        i += 1;
    }
    return .None;
}

fn sm_parseSingleSelector(selector_text: []const u8): ParsedSelector {
    let res = ParsedSelector{};
    const count = sm_splitComplexSelector(selector_text, res.segments[0..]);
    if (count == 0) {
        if (sm_trim(selector_text).len > 0) {
            res.overflow = true;
        }
        return res;
    }
    res.segment_count = count;
    let total: u32 = 0;
    let k: usize = 0;
    while (k < count) : (k += 1) {
        total = sm_addSpec(total, sm_computeCompoundSpecificity(res.segments[k].text, 0));
    }
    res.specificity = total;
    res.pseudo_element = sm_extractCompoundPseudoElement(res.segments[count - 1].text);
    return res;
}

fn sm_parseSelectorList(selector_list: []const u8): ParsedSelectorList {
    let res = ParsedSelectorList{};
    let start: usize = 0;
    let i: usize = 0;
    let p_depth: i32 = 0;
    let b_depth: i32 = 0;
    let in_q: u8 = 0;

    while (i <= selector_list.len) : (i += 1) {
        let is_sep = (i == selector_list.len);
        if (!is_sep) {
            const c = selector_list[i];
            if (in_q != 0) {
                if (c == '\\' && i + 1 < selector_list.len) {
                    i += 1;
                } else if (c == in_q) {
                    in_q = 0;
                }
                continue;
            }
            if (c == '"' || c == '\'') {
                in_q = c;
            } else if (c == '(') {
                p_depth += 1;
            } else if (c == ')') {
                if (p_depth > 0) p_depth -= 1;
            } else if (c == '[') {
                b_depth += 1;
            } else if (c == ']') {
                if (b_depth > 0) b_depth -= 1;
            } else if (c == ',' && p_depth == 0 && b_depth == 0) {
                is_sep = true;
            }
        }
        if (is_sep) {
            const part = sm_trim(selector_list[start..i]);
            if (part.len > 0) {
                if (res.count >= MAX_SELECTORS_PER_LIST) {
                    res.overflow = true;
                    return res;
                }
                const ps = sm_parseSingleSelector(part);
                if (ps.overflow) {
                    res.overflow = true;
                    return res;
                }
                if (ps.segment_count > 0) {
                    res.selectors[res.count] = ps;
                    res.count += 1;
                    if (ps.specificity > res.max_specificity) {
                        res.max_specificity = ps.specificity;
                    }
                }
            }
            start = i + 1;
        }
    }
    return res;
}

fn sm_trimQuotesAndSpace(raw: []const u8): []const u8 {
    let s = sm_trim(raw);
    if (s.len >= 2 && ((s[0] == '"' && s[s.len - 1] == '"') || (s[0] == '\'' && s[s.len - 1] == '\''))) {
        s = sm_trim(s[1 .. s.len - 1]);
    }
    return s;
}

fn sm_langMatchesRange(lang_val: []const u8, range_raw: []const u8): bool {
    const want = sm_trimQuotesAndSpace(range_raw);
    if (want.len == 0) return false;
    if (sm_eqlIgnoreCase(lang_val, want)) return true;
    if (lang_val.len > want.len && lang_val[want.len] == '-') {
        if (sm_eqlIgnoreCase(lang_val[0..want.len], want)) return true;
    }
    return false;
}

fn sm_matchLang(view: *const ElementView, el: ElementHandle, arg: []const u8): bool {
    const trimmed_arg = sm_trim(arg);
    if (trimmed_arg.len == 0) return false;

    let cur = el;
    let guard: usize = 0;
    while (cur != NULL_ELEMENT && guard < 1024) : (guard += 1) {
        if (view.isElement(cur)) {
            let raw_lang = view.attr(cur, "lang");
            if (raw_lang == null) raw_lang = view.attr(cur, "xml:lang");
            if (lang_attr := raw_lang) {
                const l = sm_trimQuotesAndSpace(lang_attr);
                if (l.len > 0) {
                    let start: usize = 0;
                    let i: usize = 0;
                    let in_q: u8 = 0;
                    while (i <= trimmed_arg.len) : (i += 1) {
                        let is_sep = (i == trimmed_arg.len);
                        if (!is_sep) {
                            const c = trimmed_arg[i];
                            if (in_q != 0) {
                                if (c == '\\' && i + 1 < trimmed_arg.len) {
                                    i += 1;
                                } else if (c == in_q) {
                                    in_q = 0;
                                }
                                continue;
                            }
                            if (c == '"' || c == '\'') {
                                in_q = c;
                            } else if (c == ',') {
                                is_sep = true;
                            }
                        }
                        if (is_sep) {
                            if (sm_langMatchesRange(l, trimmed_arg[start..i])) return true;
                            start = i + 1;
                        }
                    }
                    return false;
                }
            }
        }
        cur = view.parentOf(cur);
    }
    return false;
}

fn sm_hasSubtreeCompound(
    view: *const ElementView,
    root: ElementHandle,
    compound: []const u8,
    scope_root: ElementHandle,
    depth: usize,
): bool {
    let ch = view.firstChildOf(root);
    while (ch != NULL_ELEMENT) {
        if (view.isElement(ch)) {
            if (sm_matchCompound(view, ch, compound, null, scope_root, .None, depth)) return true;
            if (sm_hasSubtreeCompound(view, ch, compound, scope_root, depth)) return true;
        }
        ch = view.nextSiblingOf(ch);
    }
    return false;
}

fn sm_hasSubtreeSegments(
    view: *const ElementView,
    root: ElementHandle,
    segs: []const CompoundSegment,
    scope_root: ElementHandle,
    depth: usize,
): bool {
    let ch = view.firstChildOf(root);
    while (ch != NULL_ELEMENT) {
        if (view.isElement(ch)) {
            if (sm_matchSegments(view, ch, segs, null, scope_root, .None, depth)) return true;
            if (sm_hasSubtreeSegments(view, ch, segs, scope_root, depth)) return true;
        }
        ch = view.nextSiblingOf(ch);
    }
    return false;
}

fn sm_matchHasSingle(
    view: *const ElementView,
    el: ElementHandle,
    rel_raw: []const u8,
    depth: usize,
): bool {
    let rel = sm_trim(rel_raw);
    if (rel.len == 0) return false;

    let rel_comb: SelectorCombinator = .Descendant;
    if (rel[0] == '>') {
        rel_comb = .Child;
        rel = sm_trim(rel[1..rel.len]);
    } else if (rel[0] == '+') {
        rel_comb = .NextSibling;
        rel = sm_trim(rel[1..rel.len]);
    } else if (rel[0] == '~') {
        rel_comb = .SubsequentSibling;
        rel = sm_trim(rel[1..rel.len]);
    }
    if (rel.len == 0) return false;

    let segs: [MAX_COMPOUNDS]CompoundSegment = [CompoundSegment{}; MAX_COMPOUNDS];
    const count = sm_splitComplexSelector(rel, segs[0..]);
    if (count == 0) return false;

    if (rel_comb == .Descendant && sm_containsCase(rel, ":scope", true)) {
        if (sm_matchSegments(view, el, segs[0..count], null, el, .None, depth)) return true;
        if (sm_hasSubtreeSegments(view, el, segs[0..count], el, depth)) return true;
        let nxt = sm_nextElementSibling(view, el);
        while (nxt != NULL_ELEMENT) {
            if (sm_matchSegments(view, nxt, segs[0..count], null, el, .None, depth)) return true;
            if (sm_hasSubtreeSegments(view, nxt, segs[0..count], el, depth)) return true;
            nxt = sm_nextElementSibling(view, nxt);
        }
        return false;
    }

    if (count == 1) {
        if (rel_comb == .Child) {
            let ch = view.firstChildOf(el);
            while (ch != NULL_ELEMENT) {
                if (view.isElement(ch) && sm_matchCompound(view, ch, segs[0].text, null, el, .None, depth)) {
                    return true;
                }
                ch = view.nextSiblingOf(ch);
            }
            return false;
        }
        if (rel_comb == .NextSibling) {
            const nxt = sm_nextElementSibling(view, el);
            if (nxt == NULL_ELEMENT) return false;
            return sm_matchCompound(view, nxt, segs[0].text, null, el, .None, depth);
        }
        if (rel_comb == .SubsequentSibling) {
            let nxt = sm_nextElementSibling(view, el);
            while (nxt != NULL_ELEMENT) {
                if (sm_matchCompound(view, nxt, segs[0].text, null, el, .None, depth)) return true;
                nxt = sm_nextElementSibling(view, nxt);
            }
            return false;
        }
        return sm_hasSubtreeCompound(view, el, segs[0].text, el, depth);
    }

    let full_segs: [MAX_COMPOUNDS + 1]CompoundSegment = [CompoundSegment{}; MAX_COMPOUNDS + 1];
    full_segs[0] = CompoundSegment{ text: ":scope", combinator: rel_comb };
    let k: usize = 0;
    let has_desc_comb = false;
    while (k < count) : (k += 1) {
        full_segs[k + 1] = segs[k];
        if (k + 1 < count && (segs[k].combinator == .Child || segs[k].combinator == .Descendant)) {
            has_desc_comb = true;
        }
    }
    const full_slice = full_segs[0 .. count + 1];

    if (rel_comb == .Child || rel_comb == .Descendant) {
        return sm_hasSubtreeSegments(view, el, full_slice, el, depth);
    }

    let nxt = sm_nextElementSibling(view, el);
    while (nxt != NULL_ELEMENT) {
        if (sm_matchSegments(view, nxt, full_slice, null, el, .None, depth)) return true;
        if (has_desc_comb && sm_hasSubtreeSegments(view, nxt, full_slice, el, depth)) return true;
        nxt = sm_nextElementSibling(view, nxt);
    }
    return false;
}

fn sm_matchHasList(
    view: *const ElementView,
    el: ElementHandle,
    arg: []const u8,
    depth: usize,
): bool {
    let start: usize = 0;
    let i: usize = 0;
    let p_depth: i32 = 0;
    let b_depth: i32 = 0;
    let in_q: u8 = 0;

    while (i <= arg.len) : (i += 1) {
        let is_sep = (i == arg.len);
        if (!is_sep) {
            const c = arg[i];
            if (in_q != 0) {
                if (c == '\\' && i + 1 < arg.len) {
                    i += 1;
                } else if (c == in_q) {
                    in_q = 0;
                }
                continue;
            }
            if (c == '"' || c == '\'') {
                in_q = c;
            } else if (c == '(') {
                p_depth += 1;
            } else if (c == ')') {
                if (p_depth > 0) p_depth -= 1;
            } else if (c == '[') {
                b_depth += 1;
            } else if (c == ']') {
                if (b_depth > 0) b_depth -= 1;
            } else if (c == ',' && p_depth == 0 && b_depth == 0) {
                is_sep = true;
            }
        }
        if (is_sep) {
            const part = sm_trim(arg[start..i]);
            if (part.len > 0 && sm_matchHasSingle(view, el, part, depth)) {
                return true;
            }
            start = i + 1;
        }
    }
    return false;
}

fn sm_matchPseudoClass(
    view: *const ElementView,
    el: ElementHandle,
    pname: []const u8,
    arg: []const u8,
    bloom: (*const AncestorBloomFilter)?,
    scope_root: ElementHandle,
    depth: usize,
): bool {
    if (sm_eqlIgnoreCase(pname, "root")) {
        const p = view.parentOf(el);
        return p == NULL_ELEMENT || !view.isElement(p);
    }
    if (sm_eqlIgnoreCase(pname, "scope")) {
        if (scope_root != NULL_ELEMENT) {
            return el == scope_root;
        }
        const p = view.parentOf(el);
        return p == NULL_ELEMENT || !view.isElement(p);
    }
    if (sm_eqlIgnoreCase(pname, "empty")) {
        return view.isEmpty(el);
    }
    if (sm_eqlIgnoreCase(pname, "first-child")) {
        return sm_prevElementSibling(view, el) == NULL_ELEMENT;
    }
    if (sm_eqlIgnoreCase(pname, "last-child")) {
        return sm_nextElementSibling(view, el) == NULL_ELEMENT;
    }
    if (sm_eqlIgnoreCase(pname, "only-child")) {
        return sm_prevElementSibling(view, el) == NULL_ELEMENT &&
            sm_nextElementSibling(view, el) == NULL_ELEMENT;
    }
    if (sm_eqlIgnoreCase(pname, "first-of-type")) {
        return sm_firstOfType(view, el);
    }
    if (sm_eqlIgnoreCase(pname, "last-of-type")) {
        return sm_lastOfType(view, el);
    }
    if (sm_eqlIgnoreCase(pname, "only-of-type")) {
        return sm_firstOfType(view, el) && sm_lastOfType(view, el);
    }
    if (sm_eqlIgnoreCase(pname, "nth-child")) {
        const parts = sm_splitNthOf(arg);
        const f = sm_parseNthFormula(parts.formula);
        if (!f.valid) return false;
        if (parts.of_sel.len == 0) {
            const idx1 = sm_childIndex1Based(view, el);
            return sm_matchNth(idx1, f);
        }
        if (depth >= MAX_MATCH_DEPTH) return false;
        if (!sm_matchListInternal(view, el, parts.of_sel, null, scope_root, .None, depth + 1).matched) {
            return false;
        }
        let idx1: i32 = 1;
        let cur = sm_prevElementSibling(view, el);
        while (cur != NULL_ELEMENT) {
            if (sm_matchListInternal(view, cur, parts.of_sel, null, scope_root, .None, depth + 1).matched) {
                idx1 += 1;
            }
            cur = sm_prevElementSibling(view, cur);
        }
        return sm_matchNth(idx1, f);
    }
    if (sm_eqlIgnoreCase(pname, "nth-last-child")) {
        const parts = sm_splitNthOf(arg);
        const f = sm_parseNthFormula(parts.formula);
        if (!f.valid) return false;
        if (parts.of_sel.len == 0) {
            const from_end = sm_childLastIndex1Based(view, el);
            return sm_matchNth(from_end, f);
        }
        if (depth >= MAX_MATCH_DEPTH) return false;
        if (!sm_matchListInternal(view, el, parts.of_sel, null, scope_root, .None, depth + 1).matched) {
            return false;
        }
        let from_end: i32 = 1;
        let cur = sm_nextElementSibling(view, el);
        while (cur != NULL_ELEMENT) {
            if (sm_matchListInternal(view, cur, parts.of_sel, null, scope_root, .None, depth + 1).matched) {
                from_end += 1;
            }
            cur = sm_nextElementSibling(view, cur);
        }
        return sm_matchNth(from_end, f);
    }
    if (sm_eqlIgnoreCase(pname, "nth-of-type")) {
        const f = sm_parseNthFormula(arg);
        const idx1 = sm_ofTypeIndex1Based(view, el);
        return sm_matchNth(idx1, f);
    }
    if (sm_eqlIgnoreCase(pname, "nth-last-of-type")) {
        const f = sm_parseNthFormula(arg);
        const from_end = sm_ofTypeLastIndex1Based(view, el);
        return sm_matchNth(from_end, f);
    }
    if (sm_eqlIgnoreCase(pname, "hover")) {
        return view.isHovered(el);
    }
    if (sm_eqlIgnoreCase(pname, "focus")) {
        return view.isFocused(el);
    }
    if (sm_eqlIgnoreCase(pname, "focus-visible")) {
        return view.isFocusVisible(el);
    }
    if (sm_eqlIgnoreCase(pname, "target")) {
        return view.isTarget(el);
    }
    if (sm_eqlIgnoreCase(pname, "checked")) {
        return view.isChecked(el);
    }
    if (sm_eqlIgnoreCase(pname, "disabled")) {
        return view.isDisabled(el);
    }
    if (sm_eqlIgnoreCase(pname, "enabled")) {
        return !view.isDisabled(el);
    }
    if (sm_eqlIgnoreCase(pname, "lang")) {
        return sm_matchLang(view, el, arg);
    }
    if (sm_eqlIgnoreCase(pname, "not")) {
        if (depth >= MAX_MATCH_DEPTH) return false;
        const inner = sm_trim(arg);
        if (inner.len == 0) return false;
        return !sm_matchListInternal(view, el, inner, bloom, scope_root, .None, depth + 1).matched;
    }
    if (sm_eqlIgnoreCase(pname, "is") || sm_eqlIgnoreCase(pname, "matches") || sm_eqlIgnoreCase(pname, "where")) {
        if (depth >= MAX_MATCH_DEPTH) return false;
        const inner = sm_trim(arg);
        if (inner.len == 0) return false;
        return sm_matchListInternal(view, el, inner, bloom, scope_root, .None, depth + 1).matched;
    }
    if (sm_eqlIgnoreCase(pname, "has")) {
        if (depth >= MAX_MATCH_DEPTH) return false;
        const inner = sm_trim(arg);
        if (inner.len == 0) return false;
        return sm_matchHasList(view, el, inner, depth + 1);
    }
    return false;
}

fn sm_matchCompound(
    view: *const ElementView,
    el: ElementHandle,
    compound: []const u8,
    bloom: (*const AncestorBloomFilter)?,
    scope_root: ElementHandle,
    target_pseudo: PseudoElementKind,
    depth: usize,
): bool {
    if (el == NULL_ELEMENT || !view.isElement(el)) return false;
    let i: usize = 0;
    const n = compound.len;
    if (n == 0) return false;
    let seen_pseudo: PseudoElementKind = .None;

    while (i < n) {
        const c = compound[i];
        if (c == '*') {
            i += 1;
            continue;
        }
        if (c == '#') {
            i += 1;
            const end = sm_scanIdent(compound, i);
            if (end == i) return false;
            const target_id = compound[i..end];
            if (!std.mem.eql(u8, view.elementId(el), target_id)) return false;
            i = end;
            continue;
        }
        if (c == '.') {
            i += 1;
            const end = sm_scanIdent(compound, i);
            if (end == i) return false;
            const target_cls = compound[i..end];
            if (!view.hasClass(el, target_cls)) return false;
            i = end;
            continue;
        }
        if (c == '[') {
            const close = sm_findMatchingDelim(compound, i, '[', ']');
            if (close >= n) return false;
            if (!sm_matchAttrSelector(view, el, compound[i + 1 .. close])) return false;
            i = close + 1;
            continue;
        }
        if (c == ':') {
            i += 1;
            if (i < n && compound[i] == ':') {
                i += 1;
                const pe_end = sm_scanIdent(compound, i);
                if (pe_end == i) return false;
                const pe_name = compound[i..pe_end];
                i = pe_end;
                if (i < n && compound[i] == '(') {
                    const close = sm_findMatchingDelim(compound, i, '(', ')');
                    if (close >= n) return false;
                    i = close + 1;
                }
                if (target_pseudo == .None) return false;
                const pe = sm_parsePseudoElementKind(pe_name);
                if (pe != target_pseudo) return false;
                seen_pseudo = pe;
                continue;
            }
            const name_end = sm_scanIdent(compound, i);
            if (name_end == i) return false;
            const pname = compound[i..name_end];
            i = name_end;
            let arg: []const u8 = "";
            if (i < n && compound[i] == '(') {
                const close = sm_findMatchingDelim(compound, i, '(', ')');
                if (close >= n) return false;
                arg = compound[i + 1 .. close];
                i = close + 1;
            }
            if (sm_eqlIgnoreCase(pname, "before") ||
                sm_eqlIgnoreCase(pname, "after") ||
                sm_eqlIgnoreCase(pname, "first-line") ||
                sm_eqlIgnoreCase(pname, "first-letter"))
            {
                if (target_pseudo == .None) return false;
                const pe = sm_parsePseudoElementKind(pname);
                if (pe != target_pseudo) return false;
                seen_pseudo = pe;
                continue;
            }
            if (!sm_matchPseudoClass(view, el, pname, arg, bloom, scope_root, depth)) return false;
            continue;
        }
        if (sm_isIdentChar(c)) {
            const end = sm_scanIdent(compound, i);
            const target_tag = compound[i..end];
            if (!sm_eqlIgnoreCase(view.tagName(el), target_tag)) return false;
            i = end;
            continue;
        }
        // Unexpected syntax character in compound
        return false;
    }
    if (target_pseudo != .None && seen_pseudo != target_pseudo) return false;
    return true;
}

fn sm_matchChain(
    view: *const ElementView,
    el: ElementHandle,
    segs: []const CompoundSegment,
    idx: usize,
    scope_root: ElementHandle,
    depth: usize,
): bool {
    if (idx == 0) return true;
    const prev_seg = segs[idx - 1];
    const comb = prev_seg.combinator;

    if (comb == .Child) {
        const p = view.parentOf(el);
        if (p == NULL_ELEMENT || !view.isElement(p)) return false;
        if (!sm_matchCompound(view, p, prev_seg.text, null, scope_root, .None, depth)) return false;
        return sm_matchChain(view, p, segs, idx - 1, scope_root, depth);
    }
    if (comb == .Descendant) {
        let anc = view.parentOf(el);
        while (anc != NULL_ELEMENT) {
            if (view.isElement(anc) &&
                sm_matchCompound(view, anc, prev_seg.text, null, scope_root, .None, depth) &&
                sm_matchChain(view, anc, segs, idx - 1, scope_root, depth))
            {
                return true;
            }
            anc = view.parentOf(anc);
        }
        return false;
    }
    if (comb == .NextSibling) {
        const prev = sm_prevElementSibling(view, el);
        if (prev == NULL_ELEMENT) return false;
        if (!sm_matchCompound(view, prev, prev_seg.text, null, scope_root, .None, depth)) return false;
        return sm_matchChain(view, prev, segs, idx - 1, scope_root, depth);
    }
    if (comb == .SubsequentSibling) {
        let prev = sm_prevElementSibling(view, el);
        while (prev != NULL_ELEMENT) {
            if (sm_matchCompound(view, prev, prev_seg.text, null, scope_root, .None, depth) &&
                sm_matchChain(view, prev, segs, idx - 1, scope_root, depth))
            {
                return true;
            }
            prev = sm_prevElementSibling(view, prev);
        }
        return false;
    }
    return false;
}

fn sm_matchSegments(
    view: *const ElementView,
    el: ElementHandle,
    segs: []const CompoundSegment,
    bloom: (*const AncestorBloomFilter)?,
    scope_root: ElementHandle,
    target_pseudo: PseudoElementKind,
    depth: usize,
): bool {
    const count = segs.len;
    if (count == 0) return false;
    if (el == NULL_ELEMENT || !view.isElement(el)) return false;

    // 1. Match subject (rightmost) compound first
    if (!sm_matchCompound(view, el, segs[count - 1].text, bloom, scope_root, target_pseudo, depth)) {
        return false;
    }
    if (count == 1) return true;

    // 2. O(1) AncestorBloomFilter fast pruning for all ancestor compounds
    if (b := bloom) {
        let seen_ancestor_comb = false;
        let k: usize = count - 1;
        while (k > 0) {
            k -= 1;
            const c = segs[k].combinator;
            if (c == .Descendant || c == .Child) {
                seen_ancestor_comb = true;
            }
            if (seen_ancestor_comb) {
                if (!sm_compoundPassesBloom(segs[k].text, b)) {
                    return false;
                }
            }
        }
    }

    // 3. Full right-to-left combinator chain verification
    return sm_matchChain(view, el, segs, count - 1, scope_root, depth);
}

fn sm_matchSingleUncached(
    view: *const ElementView,
    el: ElementHandle,
    selector_text: []const u8,
    bloom: (*const AncestorBloomFilter)?,
    scope_root: ElementHandle,
    target_pseudo: PseudoElementKind,
    depth: usize,
): bool {
    if (depth >= MAX_MATCH_DEPTH) return false;
    if (el == NULL_ELEMENT || !view.isElement(el)) return false;

    let segs: [MAX_COMPOUNDS]CompoundSegment = [CompoundSegment{}; MAX_COMPOUNDS];
    const count = sm_splitComplexSelector(selector_text, segs[0..]);
    if (count == 0) return false;
    return sm_matchSegments(view, el, segs[0..count], bloom, scope_root, target_pseudo, depth);
}

fn sm_matchSingleInternal(
    view: *const ElementView,
    el: ElementHandle,
    selector_text: []const u8,
    bloom: (*const AncestorBloomFilter)?,
    scope_root: ElementHandle,
    target_pseudo: PseudoElementKind,
    depth: usize,
): bool {
    if (depth >= MAX_MATCH_DEPTH) return false;
    if (el == NULL_ELEMENT || !view.isElement(el)) return false;

    const cached_idx = g_selector_cache.acquire(selector_text);
    defer {
        if (cidx := cached_idx) {
            g_selector_cache.releasePin(cidx);
        }
    }
    if (cidx := cached_idx) {
        const parsed = &g_selector_cache.slots[cidx].parsed;
        if (!parsed.overflow) {
            if (parsed.count != 1) return false;
            const ps = &parsed.selectors[0];
            if (ps.pseudo_element != target_pseudo) return false;
            return sm_matchSegments(view, el, ps.segments[0..ps.segment_count], bloom, scope_root, target_pseudo, depth);
        }
    }
    return sm_matchSingleUncached(view, el, selector_text, bloom, scope_root, target_pseudo, depth);
}

fn sm_matchListUncached(
    view: *const ElementView,
    el: ElementHandle,
    selector_list: []const u8,
    bloom: (*const AncestorBloomFilter)?,
    scope_root: ElementHandle,
    target_pseudo: PseudoElementKind,
    depth: usize,
): SelectorMatchResult {
    let matched = false;
    let best_spec: u32 = 0;

    let start: usize = 0;
    let i: usize = 0;
    let p_depth: i32 = 0;
    let b_depth: i32 = 0;
    let in_q: u8 = 0;

    while (i <= selector_list.len) : (i += 1) {
        let is_sep = (i == selector_list.len);
        if (!is_sep) {
            const c = selector_list[i];
            if (in_q != 0) {
                if (c == '\\' && i + 1 < selector_list.len) {
                    i += 1;
                } else if (c == in_q) {
                    in_q = 0;
                }
                continue;
            }
            if (c == '"' || c == '\'') {
                in_q = c;
            } else if (c == '(') {
                p_depth += 1;
            } else if (c == ')') {
                if (p_depth > 0) p_depth -= 1;
            } else if (c == '[') {
                b_depth += 1;
            } else if (c == ']') {
                if (b_depth > 0) b_depth -= 1;
            } else if (c == ',' && p_depth == 0 && b_depth == 0) {
                is_sep = true;
            }
        }
        if (is_sep) {
            const part = sm_trim(selector_list[start..i]);
            if (part.len > 0) {
                if (sm_matchSingleUncached(view, el, part, bloom, scope_root, target_pseudo, depth)) {
                    matched = true;
                    const sp = sm_computeSingleSpecificity(part, depth);
                    if (sp > best_spec) best_spec = sp;
                }
            }
            start = i + 1;
        }
    }

    return SelectorMatchResult{ matched: matched, specificity: best_spec };
}

fn sm_matchListInternal(
    view: *const ElementView,
    el: ElementHandle,
    selector_list: []const u8,
    bloom: (*const AncestorBloomFilter)?,
    scope_root: ElementHandle,
    target_pseudo: PseudoElementKind,
    depth: usize,
): SelectorMatchResult {
    if (depth >= MAX_MATCH_DEPTH) return SelectorMatchResult{};
    if (el == NULL_ELEMENT || !view.isElement(el)) return SelectorMatchResult{};

    const cached_idx = g_selector_cache.acquire(selector_list);
    defer {
        if (cidx := cached_idx) {
            g_selector_cache.releasePin(cidx);
        }
    }
    if (cidx := cached_idx) {
        const parsed = &g_selector_cache.slots[cidx].parsed;
        if (!parsed.overflow) {
            let matched = false;
            let best_spec: u32 = 0;
            let s_idx: usize = 0;
            while (s_idx < parsed.count) : (s_idx += 1) {
                const ps = &parsed.selectors[s_idx];
                if (ps.pseudo_element != target_pseudo) continue;
                if (sm_matchSegments(view, el, ps.segments[0..ps.segment_count], bloom, scope_root, target_pseudo, depth)) {
                    matched = true;
                    if (ps.specificity > best_spec) best_spec = ps.specificity;
                }
            }
            return SelectorMatchResult{ matched: matched, specificity: best_spec };
        }
    }

    return sm_matchListUncached(view, el, selector_list, bloom, scope_root, target_pseudo, depth);
}

// ============================================================================
// Public SelectorMatcher API
// ============================================================================

pub struct SelectorMatcher {
    /// Compute CSS 24-bit specificity: `(ids << 16) | (classes << 8) | elements`.
    /// For a comma-separated selector list, returns the maximum specificity.
    static fn computeSpecificity(selector_text: []const u8): u32 {
        const cached_idx = g_selector_cache.acquire(selector_text);
        defer {
            if (cidx := cached_idx) {
                g_selector_cache.releasePin(cidx);
            }
        }
        if (cidx := cached_idx) {
            const parsed = &g_selector_cache.slots[cidx].parsed;
            if (!parsed.overflow) {
                return parsed.max_specificity;
            }
        }
        return sm_computeListMaxSpecificity(selector_text, 0);
    }

    /// Match a single complex selector against `el`, using optional `bloom` for O(1) ancestor pruning.
    static fn matchesSingle(
        view: *const ElementView,
        el: ElementHandle,
        selector_text: []const u8,
        bloom: (*const AncestorBloomFilter)?,
    ): bool {
        return sm_matchSingleInternal(view, el, selector_text, bloom, NULL_ELEMENT, .None, 0);
    }

    /// Match a single complex selector against `el` with an explicit `:scope` root element.
    static fn matchesSingleScoped(
        view: *const ElementView,
        el: ElementHandle,
        selector_text: []const u8,
        bloom: (*const AncestorBloomFilter)?,
        scope_root: ElementHandle,
    ): bool {
        return sm_matchSingleInternal(view, el, selector_text, bloom, scope_root, .None, 0);
    }

    /// Match a comma-separated selector list and return match status + highest matched specificity.
    static fn matchesSelectorList(
        view: *const ElementView,
        el: ElementHandle,
        selector_list: []const u8,
        bloom: (*const AncestorBloomFilter)?,
    ): SelectorMatchResult {
        return sm_matchListInternal(view, el, selector_list, bloom, NULL_ELEMENT, .None, 0);
    }

    /// Match a comma-separated selector list with an explicit `:scope` root element.
    static fn matchesSelectorListScoped(
        view: *const ElementView,
        el: ElementHandle,
        selector_list: []const u8,
        bloom: (*const AncestorBloomFilter)?,
        scope_root: ElementHandle,
    ): SelectorMatchResult {
        return sm_matchListInternal(view, el, selector_list, bloom, scope_root, .None, 0);
    }

    /// Convenience boolean match for a selector or selector list.
    static fn matches(
        view: *const ElementView,
        el: ElementHandle,
        selector_list: []const u8,
        bloom: (*const AncestorBloomFilter)?,
    ): bool {
        return sm_matchListInternal(view, el, selector_list, bloom, NULL_ELEMENT, .None, 0).matched;
    }

    /// Convenience boolean match for a selector or selector list with an explicit `:scope` root element.
    static fn matchesScoped(
        view: *const ElementView,
        el: ElementHandle,
        selector_list: []const u8,
        bloom: (*const AncestorBloomFilter)?,
        scope_root: ElementHandle,
    ): bool {
        return sm_matchListInternal(view, el, selector_list, bloom, scope_root, .None, 0).matched;
    }

    /// Extract the subject pseudo-element kind (e.g. `::before`, `::after`, `::marker`) from a single selector.
    static fn extractPseudoElement(selector_text: []const u8): PseudoElementKind {
        const cached_idx = g_selector_cache.acquire(selector_text);
        defer {
            if (cidx := cached_idx) {
                g_selector_cache.releasePin(cidx);
            }
        }
        if (cidx := cached_idx) {
            const parsed = &g_selector_cache.slots[cidx].parsed;
            if (!parsed.overflow && parsed.count == 1) {
                return parsed.selectors[0].pseudo_element;
            }
        }
        let segs: [MAX_COMPOUNDS]CompoundSegment = [CompoundSegment{}; MAX_COMPOUNDS];
        const count = sm_splitComplexSelector(selector_text, segs[0..]);
        if (count == 0) return .None;
        return sm_extractCompoundPseudoElement(segs[count - 1].text);
    }

    /// Match a selector or selector list targeting a specific pseudo-element (e.g. `.Before`, `.After`, `.Marker`).
    static fn matchesPseudoElement(
        view: *const ElementView,
        el: ElementHandle,
        selector_list: []const u8,
        target_pseudo: PseudoElementKind,
        bloom: (*const AncestorBloomFilter)?,
    ): SelectorMatchResult {
        return sm_matchListInternal(view, el, selector_list, bloom, NULL_ELEMENT, target_pseudo, 0);
    }

    /// Clear unpinned entries in the thread-local 64-slot SelectorClockCache.
    static fn clearCache() {
        g_selector_cache.clear();
    }
}
