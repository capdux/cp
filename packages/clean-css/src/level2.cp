// clean-css/src/level2.cp — Level 2 structural CSS optimizer (merging, dedup, specificity, restructuring)
// Mirrors lib/optimizer/level-2/*.js
import { isSpace, isAlpha, isAlnum, isDigit, strEq, eqIgnoreCase, startsWith, endsWith, trim } from "cap:ascii";
import {
    TokenKind,
    CssToken,
    deinitTokenList,
    startsWithIgnoreCase,
    containsByte,
    containsSlice,
    inStringListIgnoreCase,
    stripVendorPrefix,
} from "./utils.cp";
import { CleanCssContext, CleanCssOptions, CompatibilitySelectors } from "./options.cp";
import { Validator } from "./validator.cp";
import { findParentShorthand, isShorthandProperty } from "./configuration.cp";
import { compactUnusedTokens, sortRuleScopes } from "./level1.cp";
import { optimizeLevel2Properties, isComponentOf } from "./level2_props.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ---------------------------------------------------------------------------
// CSS Selector Specificity (mirrors lib/optimizer/level-2/specificity.js)
// ---------------------------------------------------------------------------
pub struct Specificity {
    pub ids: u32 = 0,
    pub classes: u32 = 0,
    pub elements: u32 = 0,

    pub fn eq(other: Specificity): bool {
        return _.ids == other.ids && _.classes == other.classes && _.elements == other.elements;
    }

    pub fn cmp(other: Specificity): i32 {
        if (_.ids != other.ids) return if (_.ids < other.ids) -1 else 1;
        if (_.classes != other.classes) return if (_.classes < other.classes) -1 else 1;
        if (_.elements != other.elements) return if (_.elements < other.elements) -1 else 1;
        return 0;
    }
}

pub fn calculateSpecificity(selector: string): Specificity {
    let spec = Specificity{};
    let i: usize = 0;
    let in_bracket = false;
    let in_single = false;
    let in_double = false;
    let escaped = false;
    let in_ident = false;

    while (i < selector.len) {
        let ch = selector[i];
        if (escaped) {
            escaped = false;
            i += 1;
            continue;
        }
        if (ch == '\\') {
            escaped = true;
            i += 1;
            continue;
        }
        if (in_single) {
            if (ch == '\'') in_single = false;
            i += 1;
            continue;
        }
        if (in_double) {
            if (ch == '"') in_double = false;
            i += 1;
            continue;
        }
        if (ch == '\'') {
            in_single = true;
            i += 1;
            continue;
        }
        if (ch == '"') {
            in_double = true;
            i += 1;
            continue;
        }
        if (in_bracket) {
            if (ch == ']') in_bracket = false;
            i += 1;
            continue;
        }

        if (ch == '#') {
            spec.ids += 1;
            in_ident = true;
            i += 1;
            continue;
        }
        if (ch == '.') {
            spec.classes += 1;
            in_ident = true;
            i += 1;
            continue;
        }
        if (ch == '[') {
            spec.classes += 1;
            in_bracket = true;
            in_ident = false;
            i += 1;
            continue;
        }
        if (ch == ':') {
            if (i + 1 < selector.len && selector[i + 1] == ':') {
                // Pseudo-element ::before, ::after
                spec.elements += 1;
                i += 2;
            } else {
                // Pseudo-class :hover, :not(...)
                spec.classes += 1;
                i += 1;
            }
            in_ident = true;
            continue;
        }
        if (ch == '*' || ch == ' ' || ch == '>' || ch == '+' || ch == '~' || ch == '(' || ch == ')') {
            in_ident = false;
            i += 1;
            continue;
        }
        if (!in_ident && (isAlpha(ch) || ch == '_' || ch == '-')) {
            spec.elements += 1;
            in_ident = true;
        }
        i += 1;
    }

    return spec;
}

// Mirrors specificities-overlap.js
pub fn specificitiesOverlap(scopes1: []const CssToken, scopes2: []const CssToken): bool {
    let i: usize = 0;
    while (i < scopes1.len) {
        let s1 = calculateSpecificity(scopes1[i].value);
        let j: usize = 0;
        while (j < scopes2.len) {
            let s2 = calculateSpecificity(scopes2[j].value);
            if (s1.eq(s2)) return true;
            j += 1;
        }
        i += 1;
    }
    return false;
}

// Mirrors rules-overlap.js
pub fn rulesOverlap(scopes1: []const CssToken, scopes2: []const CssToken): bool {
    let i: usize = 0;
    while (i < scopes1.len) {
        let j: usize = 0;
        while (j < scopes2.len) {
            if (strEq(scopes1[i].value, scopes2[j].value)) return true;
            j += 1;
        }
        i += 1;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Is-Mergeable selector check (mirrors lib/optimizer/level-2/is-mergeable.js)
// ---------------------------------------------------------------------------
pub fn isMergeableSelector(selector: string, compat: CompatibilitySelectors): bool {
    if (selector.len == 0) return false;
    // Never merge IE7 *+html hack selectors
    if (compat.ie7_hack && containsSlice(selector, "*+html")) return false;
    // Never merge vendor-prefixed pseudo-elements/classes (e.g. ::-webkit-input-placeholder)
    if (containsSlice(selector, ":-webkit-") || containsSlice(selector, "::-webkit-")
        || containsSlice(selector, ":-moz-") || containsSlice(selector, "::-moz-")
        || containsSlice(selector, ":-ms-") || containsSlice(selector, "::-ms-"))
    {
        return false;
    }

    // Check pseudo-elements and pseudo-classes against compatibility allowlists
    let i: usize = 0;
    let in_bracket = false;
    let in_single = false;
    let in_double = false;
    let pseudo_count: usize = 0;

    while (i < selector.len) {
        let ch = selector[i];
        if (in_single) {
            if (ch == '\'') in_single = false;
            i += 1;
            continue;
        }
        if (in_double) {
            if (ch == '"') in_double = false;
            i += 1;
            continue;
        }
        if (ch == '\'') {
            in_single = true;
            i += 1;
            continue;
        }
        if (ch == '"') {
            in_double = true;
            i += 1;
            continue;
        }
        if (in_bracket) {
            if (ch == ']') in_bracket = false;
            i += 1;
            continue;
        }
        if (ch == '[') {
            in_bracket = true;
            i += 1;
            continue;
        }

        if (ch == ':') {
            pseudo_count += 1;
            if (!compat.multiple_pseudo_merging && pseudo_count > 1) {
                return false;
            }
            let start = i;
            let is_elem = i + 1 < selector.len && selector[i + 1] == ':';
            let step: usize = if (is_elem) 2 else 1;
            i += step;
            while (i < selector.len && (isAlnum(selector[i]) || selector[i] == '-')) {
                i += 1;
            }
            let pseudo = selector[start..i];
            if (is_elem) {
                if (!inStringListIgnoreCase(pseudo, compat.mergeable_pseudo_elements)) {
                    return false;
                }
            } else {
                if (!inStringListIgnoreCase(pseudo, compat.mergeable_pseudo_classes)) {
                    return false;
                }
            }
            continue;
        }
        i += 1;
    }

    return true;
}

pub fn areScopesMergeable(scopes: []const CssToken, compat: CompatibilitySelectors): bool {
    if (scopes.len == 0 || scopes.len > compat.merge_limit) return false;
    let i: usize = 0;
    while (i < scopes.len) {
        if (!isMergeableSelector(scopes[i].value, compat)) return false;
        i += 1;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Reorderability checks (mirrors reorderable.js & extract-properties.js)
// ---------------------------------------------------------------------------
pub fn propertiesConflict(name1: string, name2: string): bool {
    if (strEq(name1, name2)) return true;
    let base1 = stripVendorPrefix(name1);
    let base2 = stripVendorPrefix(name2);
    if (strEq(base1, base2)) return true;
    if (isComponentOf(base1, base2, true) || isComponentOf(base2, base1, true)) return true;
    if (strEq(base1, "border") && startsWith(base2, "border-")) return true;
    if (strEq(base2, "border") && startsWith(base1, "border-")) return true;
    return false;
}

pub fn canReorderRules(rule1: CssToken, rule2: CssToken): bool {
    if (rule1.kind != TokenKind.Rule || rule2.kind != TokenKind.Rule) return false;

    // If any property in rule1 conflicts with any property in rule2, check selector overlap
    let i: usize = 0;
    while (i < rule1.body.items.len) {
        let p1 = rule1.body.items[i];
        if (p1.kind != TokenKind.Property) return false;
        let name1 = p1.propertyName();

        let j: usize = 0;
        while (j < rule2.body.items.len) {
            let p2 = rule2.body.items[j];
            if (p2.kind != TokenKind.Property) return false;
            let name2 = p2.propertyName();

            if (propertiesConflict(name1, name2)) {
                // Conflicting properties: only reorderable if values are identical
                if (!tokensEqualValues(p1, p2)) {
                    return false;
                }
            }
            j += 1;
        }
        i += 1;
    }
    return true;
}

fn tokensEqualValues(p1: CssToken, p2: CssToken): bool {
    if (p1.body.items.len != p2.body.items.len) return false;
    let i: usize = 0;
    while (i < p1.body.items.len) {
        if (!strEq(p1.body.items[i].value, p2.body.items[i].value)) return false;
        i += 1;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Canonical serialization keys for fast equality comparison
// ---------------------------------------------------------------------------
pub fn serializeScopesKey(allocator: std.mem.Allocator, scopes: []const CssToken): string! {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < scopes.len) {
        if (i > 0) out.appendByte(',')?;
        out.appendSlice(scopes[i].value)?;
        i += 1;
    }
    return out.toOwnedSlice();
}

pub fn serializeBodyKey(allocator: std.mem.Allocator, body: []const CssToken): string! {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < body.len) {
        let item = body[i];
        if (item.unused) {
            i += 1;
            continue;
        }
        if (out.items.len > 0) out.appendByte(';')?;
        if (item.kind == TokenKind.Property && item.body.items.len > 0) {
            out.appendSlice(item.body.items[0].value)?;
            out.appendByte(':')?;
            let j: usize = 1;
            while (j < item.body.items.len) {
                if (j > 1) out.appendByte(' ')?;
                out.appendSlice(item.body.items[j].value)?;
                j += 1;
            }
        } else {
            out.appendSlice(item.value)?;
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

// ---------------------------------------------------------------------------
// Merge Adjacent Rules (mirrors lib/optimizer/level-2/merge-adjacent.js)
// ---------------------------------------------------------------------------
pub fn mergeAdjacentRules(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
    context: *CleanCssContext,
    validator: Validator,
): bool! {
    let changed = false;
    let compat = context.options.compatibility.selectors;

    let i: usize = 1;
    while (i < tokens.items.len) {
        // Find previous active token
        let prev_idx: usize? = null;
        let p = i;
        while (p > 0) {
            p -= 1;
            if (!tokens.items[p].unused) {
                prev_idx = p;
                break;
            }
        }
        if (prev_idx == null) {
            i += 1;
            continue;
        }
        let pi = prev_idx.?;
        let prev = *tokens.items[pi];
        let cur = *tokens.items[i];

        if (prev.kind != TokenKind.Rule || cur.kind != TokenKind.Rule) {
            i += 1;
            continue;
        }

        let prev_scopes_key = serializeScopesKey(allocator, prev.scopes.items)?;
        defer { unsafe { allocator.free(prev_scopes_key); } }
        let cur_scopes_key = serializeScopesKey(allocator, cur.scopes.items)?;
        defer { unsafe { allocator.free(cur_scopes_key); } }

        // Case A: Identical selectors -> merge declarations into prev
        if (strEq(prev_scopes_key, cur_scopes_key)) {
            let k: usize = 0;
            while (k < cur.body.items.len) {
                let c = cur.body.items[k].clone(allocator)?;
                prev.body.append(allocator, c)?;
                k += 1;
            }
            optimizeLevel2Properties(allocator, *prev.body, context, validator)?;
            cur.unused = true;
            changed = true;
            i += 1;
            continue;
        }

        // Case B: Identical bodies -> merge selectors if mergeable
        if (areScopesMergeable(prev.scopes.items, compat)
            && areScopesMergeable(cur.scopes.items, compat)
            && prev.scopes.items.len + cur.scopes.items.len <= compat.merge_limit)
        {
            let prev_body_key = serializeBodyKey(allocator, prev.body.items)?;
            defer { unsafe { allocator.free(prev_body_key); } }
            let cur_body_key = serializeBodyKey(allocator, cur.body.items)?;
            defer { unsafe { allocator.free(cur_body_key); } }

            if (prev_body_key.len > 0 && strEq(prev_body_key, cur_body_key)) {
                appendUniqueScopes(allocator, *prev.scopes, cur.scopes.items)?;
                sortRuleScopes(*prev.scopes, context.options.level.level1.selectors_sorting_method);
                cur.unused = true;
                changed = true;
            }
        }

        i += 1;
    }

    if (changed) {
        compactUnusedTokens(allocator, tokens);
    }
    return changed;
}

fn appendUniqueScopes(
    allocator: std.mem.Allocator,
    dst: *std.ArrayList(CssToken),
    src: []const CssToken,
)! {
    let i: usize = 0;
    while (i < src.len) {
        let exists = false;
        let j: usize = 0;
        while (j < dst.items.len) {
            if (strEq(dst.items[j].value, src[i].value)) {
                exists = true;
                break;
            }
            j += 1;
        }
        if (!exists) {
            let c = src[i].clone(allocator)?;
            dst.append(allocator, c)?;
        }
        i += 1;
    }
}

// ---------------------------------------------------------------------------
// Remove Duplicate Rules (mirrors lib/optimizer/level-2/remove-duplicates.js)
// ---------------------------------------------------------------------------
pub fn removeDuplicateRules(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
): bool! {
    let changed = false;
    let i: usize = 0;
    while (i < tokens.items.len) {
        if (tokens.items[i].unused || tokens.items[i].kind != TokenKind.Rule) {
            i += 1;
            continue;
        }
        let s1 = serializeScopesKey(allocator, tokens.items[i].scopes.items)?;
        defer { unsafe { allocator.free(s1); } }
        let b1 = serializeBodyKey(allocator, tokens.items[i].body.items)?;
        defer { unsafe { allocator.free(b1); } }

        let j = i + 1;
        while (j < tokens.items.len) {
            if (tokens.items[j].unused || tokens.items[j].kind != TokenKind.Rule) {
                j += 1;
                continue;
            }
            let s2 = serializeScopesKey(allocator, tokens.items[j].scopes.items)?;
            defer { unsafe { allocator.free(s2); } }
            if (strEq(s1, s2)) {
                let b2 = serializeBodyKey(allocator, tokens.items[j].body.items)?;
                defer { unsafe { allocator.free(b2); } }
                if (strEq(b1, b2)) {
                    // Exact duplicate: remove earlier one if reorderable across intervening rules
                    let can_drop_earlier = true;
                    let mid = i + 1;
                    while (mid < j) {
                        if (!tokens.items[mid].unused && !canReorderRules(tokens.items[i], tokens.items[mid])) {
                            can_drop_earlier = false;
                            break;
                        }
                        mid += 1;
                    }
                    if (can_drop_earlier) {
                        tokens.items[i].unused = true;
                        changed = true;
                        break;
                    }
                }
            }
            j += 1;
        }
        i += 1;
    }

    if (changed) {
        compactUnusedTokens(allocator, tokens);
    }
    return changed;
}

// ---------------------------------------------------------------------------
// Merge Non-Adjacent Rules by Selector (mirrors merge-non-adjacent-by-selector.js)
// ---------------------------------------------------------------------------
pub fn mergeNonAdjacentBySelector(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
    context: *CleanCssContext,
    validator: Validator,
): bool! {
    let changed = false;
    let i: usize = 0;
    while (i < tokens.items.len) {
        if (tokens.items[i].unused || tokens.items[i].kind != TokenKind.Rule) {
            i += 1;
            continue;
        }
        let s1 = serializeScopesKey(allocator, tokens.items[i].scopes.items)?;
        defer { unsafe { allocator.free(s1); } }

        let j = i + 1;
        while (j < tokens.items.len) {
            if (tokens.items[j].unused) {
                j += 1;
                continue;
            }
            if (tokens.items[j].kind != TokenKind.Rule) {
                // Stop scanning past non-rule barriers
                break;
            }
            let s2 = serializeScopesKey(allocator, tokens.items[j].scopes.items)?;
            defer { unsafe { allocator.free(s2); } }
            if (strEq(s1, s2)) {
                // Check if rule[i] can move down to rule[j]
                let can_move_down = true;
                let mid = i + 1;
                while (mid < j) {
                    if (!tokens.items[mid].unused && !canReorderRules(tokens.items[i], tokens.items[mid])) {
                        can_move_down = false;
                        break;
                    }
                    mid += 1;
                }
                if (can_move_down) {
                    // Prepend i's properties before j's properties
                    let merged_body = std.ArrayList(CssToken).empty;
                    errdefer deinitTokenList(allocator, *merged_body);
                    let a: usize = 0;
                    while (a < tokens.items[i].body.items.len) {
                        merged_body.append(allocator, tokens.items[i].body.items[a].clone(allocator)?)?;
                        a += 1;
                    }
                    let b: usize = 0;
                    while (b < tokens.items[j].body.items.len) {
                        merged_body.append(allocator, tokens.items[j].body.items[b].clone(allocator)?)?;
                        b += 1;
                    }
                    deinitTokenList(allocator, *tokens.items[j].body);
                    tokens.items[j].body = merged_body;
                    optimizeLevel2Properties(allocator, *tokens.items[j].body, context, validator)?;
                    tokens.items[i].unused = true;
                    changed = true;
                    break;
                }
            }
            j += 1;
        }
        i += 1;
    }

    if (changed) {
        compactUnusedTokens(allocator, tokens);
    }
    return changed;
}

// ---------------------------------------------------------------------------
// Merge Non-Adjacent Rules by Body (mirrors merge-non-adjacent-by-body.js)
// ---------------------------------------------------------------------------
pub fn mergeNonAdjacentByBody(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
    context: *CleanCssContext,
): bool! {
    let changed = false;
    let compat = context.options.compatibility.selectors;

    let i: usize = 0;
    while (i < tokens.items.len) {
        if (tokens.items[i].unused || tokens.items[i].kind != TokenKind.Rule) {
            i += 1;
            continue;
        }
        if (!areScopesMergeable(tokens.items[i].scopes.items, compat)) {
            i += 1;
            continue;
        }
        let b1 = serializeBodyKey(allocator, tokens.items[i].body.items)?;
        defer { unsafe { allocator.free(b1); } }
        if (b1.len == 0) {
            i += 1;
            continue;
        }

        let j = i + 1;
        while (j < tokens.items.len) {
            if (tokens.items[j].unused) {
                j += 1;
                continue;
            }
            if (tokens.items[j].kind != TokenKind.Rule) {
                break;
            }
            if (areScopesMergeable(tokens.items[j].scopes.items, compat)
                && tokens.items[i].scopes.items.len + tokens.items[j].scopes.items.len <= compat.merge_limit)
            {
                let b2 = serializeBodyKey(allocator, tokens.items[j].body.items)?;
                defer { unsafe { allocator.free(b2); } }
                if (strEq(b1, b2)) {
                    let can_move_down = true;
                    let mid = i + 1;
                    while (mid < j) {
                        if (!tokens.items[mid].unused && !canReorderRules(tokens.items[i], tokens.items[mid])) {
                            can_move_down = false;
                            break;
                        }
                        mid += 1;
                    }
                    if (can_move_down) {
                        appendUniqueScopes(allocator, *tokens.items[j].scopes, tokens.items[i].scopes.items)?;
                        sortRuleScopes(*tokens.items[j].scopes, context.options.level.level1.selectors_sorting_method);
                        tokens.items[i].unused = true;
                        changed = true;
                        break;
                    }
                }
            }
            j += 1;
        }
        i += 1;
    }

    if (changed) {
        compactUnusedTokens(allocator, tokens);
    }
    return changed;
}

// ---------------------------------------------------------------------------
// Reduce Non-Adjacent Rules (mirrors reduce-non-adjacent.js)
// Removes declarations in earlier rules overridden by later rules with the same selector
// ---------------------------------------------------------------------------
pub fn reduceNonAdjacentRules(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
): bool! {
    let changed = false;
    let i: usize = 0;
    while (i < tokens.items.len) {
        if (tokens.items[i].unused || tokens.items[i].kind != TokenKind.Rule) {
            i += 1;
            continue;
        }
        let s1 = serializeScopesKey(allocator, tokens.items[i].scopes.items)?;
        defer { unsafe { allocator.free(s1); } }

        let j = i + 1;
        while (j < tokens.items.len) {
            if (tokens.items[j].unused || tokens.items[j].kind != TokenKind.Rule) {
                j += 1;
                continue;
            }
            let s2 = serializeScopesKey(allocator, tokens.items[j].scopes.items)?;
            defer { unsafe { allocator.free(s2); } }
            if (strEq(s1, s2)) {
                // Remove any property in i that is identically named & overridden in j
                let pi: usize = 0;
                while (pi < tokens.items[i].body.items.len) {
                    let p1 = *tokens.items[i].body.items[pi];
                    if (p1.unused || p1.kind != TokenKind.Property) {
                        pi += 1;
                        continue;
                    }
                    let pj: usize = 0;
                    while (pj < tokens.items[j].body.items.len) {
                        let p2 = tokens.items[j].body.items[pj];
                        if (!p2.unused && p2.kind == TokenKind.Property
                            && strEq(p1.propertyName(), p2.propertyName())
                            && (!p1.is_important || p2.is_important))
                        {
                            p1.unused = true;
                            changed = true;
                            break;
                        }
                        pj += 1;
                    }
                    pi += 1;
                }
                compactUnusedTokens(allocator, *tokens.items[i].body);
                if (tokens.items[i].body.items.len == 0) {
                    tokens.items[i].unused = true;
                    break;
                }
            }
            j += 1;
        }
        i += 1;
    }

    if (changed) {
        compactUnusedTokens(allocator, tokens);
    }
    return changed;
}

// ---------------------------------------------------------------------------
// Merge @media Queries (mirrors merge-media-queries.js)
// ---------------------------------------------------------------------------
pub fn mergeMediaQueries(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
): bool! {
    let changed = false;
    let i: usize = 0;
    while (i < tokens.items.len) {
        if (tokens.items[i].unused || tokens.items[i].kind != TokenKind.NestedBlock) {
            i += 1;
            continue;
        }
        let s1 = serializeScopesKey(allocator, tokens.items[i].scopes.items)?;
        defer { unsafe { allocator.free(s1); } }
        if (!startsWithIgnoreCase(s1, "@media")) {
            i += 1;
            continue;
        }

        let j = i + 1;
        while (j < tokens.items.len) {
            if (tokens.items[j].unused) {
                j += 1;
                continue;
            }
            if (tokens.items[j].kind == TokenKind.NestedBlock) {
                let s2 = serializeScopesKey(allocator, tokens.items[j].scopes.items)?;
                defer { unsafe { allocator.free(s2); } }
                if (strEq(s1, s2)) {
                    // Only merge adjacent or safely reorderable @media blocks
                    let can_merge = (j == i + 1);
                    if (can_merge) {
                        let k: usize = 0;
                        while (k < tokens.items[j].body.items.len) {
                            let c = tokens.items[j].body.items[k].clone(allocator)?;
                            tokens.items[i].body.append(allocator, c)?;
                            k += 1;
                        }
                        tokens.items[j].unused = true;
                        changed = true;
                    }
                    break;
                }
            }
            break;
        }
        i += 1;
    }

    if (changed) {
        compactUnusedTokens(allocator, tokens);
    }
    return changed;
}

// ---------------------------------------------------------------------------
// Remove Duplicate @font-face & @media Blocks
// Mirrors remove-duplicate-font-at-rules.js & remove-duplicate-media-queries.js
// ---------------------------------------------------------------------------
pub fn removeDuplicateFontAtRules(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
): bool! {
    let changed = false;
    let i: usize = 0;
    while (i < tokens.items.len) {
        if (tokens.items[i].unused || tokens.items[i].kind != TokenKind.AtRuleBlock) {
            i += 1;
            continue;
        }
        if (tokens.items[i].scopes.items.len == 0 || !startsWithIgnoreCase(tokens.items[i].scopes.items[0].value, "@font-face")) {
            i += 1;
            continue;
        }
        let b1 = serializeBodyKey(allocator, tokens.items[i].body.items)?;
        defer { unsafe { allocator.free(b1); } }

        let j = i + 1;
        while (j < tokens.items.len) {
            if (!tokens.items[j].unused && tokens.items[j].kind == TokenKind.AtRuleBlock
                && tokens.items[j].scopes.items.len > 0
                && startsWithIgnoreCase(tokens.items[j].scopes.items[0].value, "@font-face"))
            {
                let b2 = serializeBodyKey(allocator, tokens.items[j].body.items)?;
                defer { unsafe { allocator.free(b2); } }
                if (strEq(b1, b2)) {
                    tokens.items[j].unused = true;
                    changed = true;
                }
            }
            j += 1;
        }
        i += 1;
    }

    if (changed) {
        compactUnusedTokens(allocator, tokens);
    }
    return changed;
}

pub fn removeDuplicateMediaQueries(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
): bool! {
    let changed = false;
    let i: usize = 0;
    while (i < tokens.items.len) {
        if (tokens.items[i].unused || tokens.items[i].kind != TokenKind.NestedBlock) {
            i += 1;
            continue;
        }
        let s1 = serializeScopesKey(allocator, tokens.items[i].scopes.items)?;
        defer { unsafe { allocator.free(s1); } }
        if (!startsWithIgnoreCase(s1, "@media")) {
            i += 1;
            continue;
        }

        let j = i + 1;
        while (j < tokens.items.len) {
            if (!tokens.items[j].unused && tokens.items[j].kind == TokenKind.NestedBlock) {
                let s2 = serializeScopesKey(allocator, tokens.items[j].scopes.items)?;
                defer { unsafe { allocator.free(s2); } }
                if (strEq(s1, s2) && nestedBlocksEqual(allocator, tokens.items[i].body.items, tokens.items[j].body.items)?) {
                    tokens.items[i].unused = true;
                    changed = true;
                    break;
                }
            }
            j += 1;
        }
        i += 1;
    }

    if (changed) {
        compactUnusedTokens(allocator, tokens);
    }
    return changed;
}

fn nestedBlocksEqual(allocator: std.mem.Allocator, a: []const CssToken, b: []const CssToken): bool! {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i].kind != b[i].kind) return false;
        let sa = serializeScopesKey(allocator, a[i].scopes.items)?;
        defer { unsafe { allocator.free(sa); } }
        let sb = serializeScopesKey(allocator, b[i].scopes.items)?;
        defer { unsafe { allocator.free(sb); } }
        if (!strEq(sa, sb)) return false;
        let ba = serializeBodyKey(allocator, a[i].body.items)?;
        defer { unsafe { allocator.free(ba); } }
        let bb = serializeBodyKey(allocator, b[i].body.items)?;
        defer { unsafe { allocator.free(bb); } }
        if (!strEq(ba, bb)) return false;
        i += 1;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Remove Unused At-Rules (mirrors remove-unused-at-rules.js)
// Removes @keyframes whose names are never referenced by any animation/animation-name property
// ---------------------------------------------------------------------------
pub fn removeUnusedAtRules(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
): bool! {
    let used_anims = std.ArrayList(string).empty;
    defer used_anims.deinit(allocator);

    collectUsedAnimationNames(allocator, tokens.items, *used_anims)?;

    let changed = false;
    let i: usize = 0;
    while (i < tokens.items.len) {
        let tok = *tokens.items[i];
        if (!tok.unused && tok.kind == TokenKind.NestedBlock && tok.scopes.items.len > 0) {
            let hdr = tok.scopes.items[0].value;
            if (startsWithIgnoreCase(hdr, "@keyframes ") || startsWithIgnoreCase(hdr, "@-webkit-keyframes ")
                || startsWithIgnoreCase(hdr, "@-moz-keyframes "))
            {
                // Extract animation name after space
                let sp: usize = 0;
                while (sp < hdr.len && !isSpace(hdr[sp])) sp += 1;
                let anim_name = trim(hdr[sp..]);
                let is_used = false;
                let u: usize = 0;
                while (u < used_anims.items.len) {
                    if (strEq(used_anims.items[u], anim_name)) {
                        is_used = true;
                        break;
                    }
                    u += 1;
                }
                if (!is_used && anim_name.len > 0) {
                    tok.unused = true;
                    changed = true;
                }
            }
        }
        i += 1;
    }

    if (changed) {
        compactUnusedTokens(allocator, tokens);
    }
    return changed;
}

fn collectUsedAnimationNames(
    allocator: std.mem.Allocator,
    tokens: []const CssToken,
    out: *std.ArrayList(string),
)! {
    let i: usize = 0;
    while (i < tokens.len) {
        let tok = tokens[i];
        if (tok.kind == TokenKind.Rule || tok.kind == TokenKind.AtRuleBlock) {
            let p: usize = 0;
            while (p < tok.body.items.len) {
                let prop = tok.body.items[p];
                if (prop.kind == TokenKind.Property && prop.body.items.len > 1) {
                    let pname = stripVendorPrefix(prop.body.items[0].value);
                    if (strEq(pname, "animation") || strEq(pname, "animation-name")) {
                        let v: usize = 1;
                        while (v < prop.body.items.len) {
                            out.append(allocator, prop.body.items[v].value)?;
                            v += 1;
                        }
                    }
                }
                p += 1;
            }
        } else if (tok.kind == TokenKind.NestedBlock) {
            collectUsedAnimationNames(allocator, tok.body.items, out)?;
        }
        i += 1;
    }
}

// ---------------------------------------------------------------------------
// Top-level Level 2 Optimizer (mirrors lib/optimizer/level-2/optimize.js)
// ---------------------------------------------------------------------------
pub fn level2Optimize(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
    context: *CleanCssContext,
    is_top_level: bool,
)! {
    let l2 = context.options.level.level2;
    let validator = Validator.init(context.options.compatibility);

    // 1. Optimize properties inside every Rule & AtRuleBlock, and recurse into NestedBlocks
    let i: usize = 0;
    while (i < tokens.items.len) {
        let tok = *tokens.items[i];
        switch (tok.kind) {
            .Rule => {
                optimizeLevel2Properties(allocator, *tok.body, context, validator)?;
                if (l2.remove_empty && tok.body.items.len == 0) {
                    tok.unused = true;
                }
            }
            .AtRuleBlock => {
                optimizeLevel2Properties(allocator, *tok.body, context, validator)?;
                if (l2.remove_empty && tok.body.items.len == 0) {
                    tok.unused = true;
                }
            }
            .NestedBlock => {
                // Do not run structural rule merging inside @keyframes
                let is_kf = tok.scopes.items.len > 0
                    && (startsWithIgnoreCase(tok.scopes.items[0].value, "@keyframes")
                        || startsWithIgnoreCase(tok.scopes.items[0].value, "@-webkit-keyframes")
                        || startsWithIgnoreCase(tok.scopes.items[0].value, "@-moz-keyframes"));
                if (!is_kf) {
                    level2Optimize(allocator, *tok.body, context, false)?;
                }
                if (l2.remove_empty && tok.body.items.len == 0) {
                    tok.unused = true;
                }
            }
            else => {}
        }
        i += 1;
    }
    compactUnusedTokens(allocator, tokens);

    // 2. Iterative structural optimization passes (bounded to 8 passes for guaranteed termination)
    let pass: usize = 0;
    while (pass < 8) {
        let changed = false;

        if (l2.remove_duplicate_font_rules) {
            if (removeDuplicateFontAtRules(allocator, tokens)?) changed = true;
        }
        if (l2.remove_duplicate_media_blocks) {
            if (removeDuplicateMediaQueries(allocator, tokens)?) changed = true;
        }
        if (l2.merge_media) {
            if (mergeMediaQueries(allocator, tokens)?) changed = true;
        }
        if (l2.remove_duplicate_rules) {
            if (removeDuplicateRules(allocator, tokens)?) changed = true;
        }
        if (l2.merge_adjacent_rules) {
            if (mergeAdjacentRules(allocator, tokens, context, validator)?) changed = true;
        }
        if (l2.reduce_non_adjacent_rules) {
            if (reduceNonAdjacentRules(allocator, tokens)?) changed = true;
        }
        if (l2.merge_non_adjacent_rules) {
            if (mergeNonAdjacentBySelector(allocator, tokens, context, validator)?) changed = true;
            if (mergeNonAdjacentByBody(allocator, tokens, context)?) changed = true;
        }

        if (!changed) break;
        pass += 1;
    }

    // 3. Remove unused @keyframes at top level if requested
    if (is_top_level && l2.remove_unused_at_rules) {
        * = removeUnusedAtRules(allocator, tokens)?;
    }

    // 4. Final empty rule cleanup
    if (l2.remove_empty) {
        let k: usize = 0;
        while (k < tokens.items.len) {
            let tok = *tokens.items[k];
            if ((tok.kind == TokenKind.Rule || tok.kind == TokenKind.AtRuleBlock || tok.kind == TokenKind.NestedBlock)
                && tok.body.items.len == 0)
            {
                tok.unused = true;
            }
            k += 1;
        }
        compactUnusedTokens(allocator, tokens);
    }
}
