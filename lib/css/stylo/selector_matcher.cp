// lib/css/stylo/selector_matcher.cp
// Servo Stylo-inspired DOM-agnostic CSS3 Selector Parser & Matcher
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

pub struct SelectorMatchResult {
    matched: bool = false,
    specificity: u32 = 0,
}

struct CompoundSegment {
    text: []const u8 = "",
    combinator: SelectorCombinator = .None,
}

struct NthFormula {
    a: i32 = 0,
    b: i32 = 0,
    valid: bool = false,
}

const MAX_COMPOUNDS: usize = 32;
const MAX_MATCH_DEPTH: usize = 16;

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
    if (inner[i] == '"' || inner[i] == '\'') {
        const q = inner[i];
        i += 1;
        const val_start = i;
        while (i < inner.len && inner[i] != q) : (i += 1) {
            if (inner[i] == '\\' && i + 1 < inner.len) i += 1;
        }
        expected = inner[val_start..i];
        if (i < inner.len && inner[i] == q) i += 1;
    } else {
        const val_start = i;
        while (i < inner.len && !sm_isSpace(inner[i])) : (i += 1) {}
        expected = inner[val_start..i];
    }

    // Optional case-sensitivity flag (i / I / s / S)
    while (i < inner.len && sm_isSpace(inner[i])) : (i += 1) {}
    let ci = false;
    if (i < inner.len && (inner[i] == 'i' || inner[i] == 'I')) {
        ci = true;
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
            const part = sm_trim(list_raw[start..i]);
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
            } else if (sm_eqlIgnoreCase(pname, "where")) {
                // :where() always has 0 specificity
            } else if (sm_eqlIgnoreCase(pname, "is") || sm_eqlIgnoreCase(pname, "not")) {
                extra = sm_addSpec(extra, sm_computeListMaxSpecificity(arg, depth + 1));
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

fn sm_matchPseudoClass(
    view: *const ElementView,
    el: ElementHandle,
    pname: []const u8,
    arg: []const u8,
    bloom: (*const AncestorBloomFilter)?,
    depth: usize,
): bool {
    if (sm_eqlIgnoreCase(pname, "root")) {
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
    if (sm_eqlIgnoreCase(pname, "nth-child")) {
        const f = sm_parseNthFormula(arg);
        const idx1 = sm_childIndex1Based(view, el);
        return sm_matchNth(idx1, f);
    }
    if (sm_eqlIgnoreCase(pname, "hover")) {
        return view.isHovered(el);
    }
    if (sm_eqlIgnoreCase(pname, "focus")) {
        return view.isFocused(el);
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
    if (sm_eqlIgnoreCase(pname, "not")) {
        if (depth >= MAX_MATCH_DEPTH) return false;
        const inner = sm_trim(arg);
        if (inner.len == 0) return false;
        return !sm_matchListInternal(view, el, inner, bloom, depth + 1).matched;
    }
    if (sm_eqlIgnoreCase(pname, "is") || sm_eqlIgnoreCase(pname, "where")) {
        if (depth >= MAX_MATCH_DEPTH) return false;
        const inner = sm_trim(arg);
        if (inner.len == 0) return false;
        return sm_matchListInternal(view, el, inner, bloom, depth + 1).matched;
    }
    return false;
}

fn sm_matchCompound(
    view: *const ElementView,
    el: ElementHandle,
    compound: []const u8,
    bloom: (*const AncestorBloomFilter)?,
    depth: usize,
): bool {
    if (el == NULL_ELEMENT || !view.isElement(el)) return false;
    let i: usize = 0;
    const n = compound.len;
    if (n == 0) return false;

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
                // Pseudo-element (e.g. ::before / ::after) does not match normal elements
                return false;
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
            if (!sm_matchPseudoClass(view, el, pname, arg, bloom, depth)) return false;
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
    return true;
}

fn sm_matchChain(
    view: *const ElementView,
    el: ElementHandle,
    segs: []const CompoundSegment,
    idx: usize,
    depth: usize,
): bool {
    if (idx == 0) return true;
    const prev_seg = segs[idx - 1];
    const comb = prev_seg.combinator;

    if (comb == .Child) {
        const p = view.parentOf(el);
        if (p == NULL_ELEMENT || !view.isElement(p)) return false;
        if (!sm_matchCompound(view, p, prev_seg.text, null, depth)) return false;
        return sm_matchChain(view, p, segs, idx - 1, depth);
    }
    if (comb == .Descendant) {
        let anc = view.parentOf(el);
        while (anc != NULL_ELEMENT) {
            if (view.isElement(anc) &&
                sm_matchCompound(view, anc, prev_seg.text, null, depth) &&
                sm_matchChain(view, anc, segs, idx - 1, depth))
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
        if (!sm_matchCompound(view, prev, prev_seg.text, null, depth)) return false;
        return sm_matchChain(view, prev, segs, idx - 1, depth);
    }
    if (comb == .SubsequentSibling) {
        let prev = sm_prevElementSibling(view, el);
        while (prev != NULL_ELEMENT) {
            if (sm_matchCompound(view, prev, prev_seg.text, null, depth) &&
                sm_matchChain(view, prev, segs, idx - 1, depth))
            {
                return true;
            }
            prev = sm_prevElementSibling(view, prev);
        }
        return false;
    }
    return false;
}

fn sm_matchSingleInternal(
    view: *const ElementView,
    el: ElementHandle,
    selector_text: []const u8,
    bloom: (*const AncestorBloomFilter)?,
    depth: usize,
): bool {
    if (depth >= MAX_MATCH_DEPTH) return false;
    if (el == NULL_ELEMENT || !view.isElement(el)) return false;

    let segs: [MAX_COMPOUNDS]CompoundSegment = [CompoundSegment{}; MAX_COMPOUNDS];
    const count = sm_splitComplexSelector(selector_text, segs[0..]);
    if (count == 0) return false;

    // 1. Match subject (rightmost) compound first
    if (!sm_matchCompound(view, el, segs[count - 1].text, bloom, depth)) {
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
    return sm_matchChain(view, el, segs[0..count], count - 1, depth);
}

fn sm_matchListInternal(
    view: *const ElementView,
    el: ElementHandle,
    selector_list: []const u8,
    bloom: (*const AncestorBloomFilter)?,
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
                if (sm_matchSingleInternal(view, el, part, bloom, depth)) {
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

// ============================================================================
// Public SelectorMatcher API
// ============================================================================

pub struct SelectorMatcher {
    /// Compute CSS 24-bit specificity: `(ids << 16) | (classes << 8) | elements`.
    /// For a comma-separated selector list, returns the maximum specificity.
    static fn computeSpecificity(selector_text: []const u8): u32 {
        return sm_computeListMaxSpecificity(selector_text, 0);
    }

    /// Match a single complex selector against `el`, using optional `bloom` for O(1) ancestor pruning.
    static fn matchesSingle(
        view: *const ElementView,
        el: ElementHandle,
        selector_text: []const u8,
        bloom: (*const AncestorBloomFilter)?,
    ): bool {
        return sm_matchSingleInternal(view, el, selector_text, bloom, 0);
    }

    /// Match a comma-separated selector list and return match status + highest matched specificity.
    static fn matchesSelectorList(
        view: *const ElementView,
        el: ElementHandle,
        selector_list: []const u8,
        bloom: (*const AncestorBloomFilter)?,
    ): SelectorMatchResult {
        return sm_matchListInternal(view, el, selector_list, bloom, 0);
    }

    /// Convenience boolean match for a selector or selector list.
    static fn matches(
        view: *const ElementView,
        el: ElementHandle,
        selector_list: []const u8,
        bloom: (*const AncestorBloomFilter)?,
    ): bool {
        return sm_matchListInternal(view, el, selector_list, bloom, 0).matched;
    }
}
