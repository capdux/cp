// clean-css/src/restructure.cp — Level 2 rule restructuring & rule duplicate tidying
// Mirrors lib/optimizer/level-2/restructure.js, tidy-rule-duplicates.js, and restore-with-components.js
import { strEq, eqIgnoreCase } from "cap:ascii";
import {
    TokenKind,
    CssToken,
    deinitTokenList,
    stripVendorPrefix,
} from "./utils.cp";
import { CleanCssContext, CleanCssOptions } from "./options.cp";
import { Validator } from "./validator.cp";
import { compactUnusedTokens, sortRuleScopes } from "./level1.cp";
import {
    isMergeableSelector,
    areScopesMergeable,
    canReorderRules,
    propertiesConflict,
    rulesOverlap,
    specificitiesOverlap,
    serializeScopesKey,
    serializeBodyKey,
} from "./level2.cp";
import {
    WrappedProperty,
    deinitWrappedList,
    wrapForOptimizing,
    restoreFromOptimizing,
    restoreShorthandValues,
} from "./property_ops.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ---------------------------------------------------------------------------
// Tidy duplicate selectors within each rule (mirrors tidy-rule-duplicates.js)
// ---------------------------------------------------------------------------
pub fn tidyRuleDuplicates(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
): bool! {
    let changed = false;
    let i: usize = 0;
    while (i < tokens.items.len) {
        let tok = *tokens.items[i];
        if (!tok.unused && tok.kind == TokenKind.Rule && tok.scopes.items.len > 1) {
            let write_idx: usize = 0;
            let r: usize = 0;
            while (r < tok.scopes.items.len) {
                let is_dup = false;
                let p: usize = 0;
                while (p < write_idx) {
                    if (strEq(tok.scopes.items[p].value, tok.scopes.items[r].value)) {
                        is_dup = true;
                        break;
                    }
                    p += 1;
                }
                if (is_dup) {
                    tok.scopes.items[r].deinit(allocator);
                    changed = true;
                } else {
                    if (write_idx != r) {
                        tok.scopes.items[write_idx] = tok.scopes.items[r];
                    }
                    write_idx += 1;
                }
                r += 1;
            }
            tok.scopes.shrinkRetainingCapacity(write_idx);
        }
        i += 1;
    }
    return changed;
}

// ---------------------------------------------------------------------------
// Restore property with its components (mirrors restore-with-components.js)
// ---------------------------------------------------------------------------
pub fn restoreWithComponents(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
): bool! {
    if (prop.components.items.len == 0) return false;
    return restoreShorthandValues(allocator, prop);
}

// ---------------------------------------------------------------------------
// Property signature helper for restructuring matching
// ---------------------------------------------------------------------------
pub fn propertySignature(allocator: std.mem.Allocator, prop: CssToken): string! {
    let out = OwnedBytes.init(allocator);

    if (prop.kind == TokenKind.Property && prop.body.items.len > 0) {
        out.appendSlice(prop.body.items[0].value)?;
        out.appendByte(':')?;
        let j: usize = 1;
        while (j < prop.body.items.len) {
            if (j > 1) out.appendByte(' ')?;
            out.appendSlice(prop.body.items[j].value)?;
            j += 1;
        }
    }
    return out.toOwnedSlice();
}

// ---------------------------------------------------------------------------
// Check if a property can be safely extracted from rule[idx] and hoisted/moved
// across intervening rules [from_idx+1 .. to_idx-1]
// ---------------------------------------------------------------------------
fn canMovePropertyAcross(
    prop_name: string,
    prop_sig: string,
    intervening_rule: CssToken,
    allocator: std.mem.Allocator,
): bool! {
    if (intervening_rule.kind != TokenKind.Rule) return false;
    let k: usize = 0;
    while (k < intervening_rule.body.items.len) {
        let other = intervening_rule.body.items[k];
        if (other.unused || other.kind != TokenKind.Property) {
            k += 1;
            continue;
        }
        let other_name = other.propertyName();
        if (propertiesConflict(prop_name, other_name)) {
            let other_sig = propertySignature(allocator, other)?;
            defer { unsafe { allocator.free(other_sig); } }
            if (!strEq(prop_sig, other_sig)) {
                return false;
            }
        }
        k += 1;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Measure byte savings of extracting shared properties between two rules
// ---------------------------------------------------------------------------
struct SharedPropertyPair {
    idx_a: usize,
    idx_b: usize,
    byte_len: usize,
}

fn findSharedProperties(
    allocator: std.mem.Allocator,
    rule_a: CssToken,
    rule_b: CssToken,
    tokens: []const CssToken,
    idx_a: usize,
    idx_b: usize,
): std.ArrayList(SharedPropertyPair)! {
    let shared = std.ArrayList(SharedPropertyPair).empty;
    errdefer shared.deinit(allocator);

    let i: usize = 0;
    while (i < rule_a.body.items.len) {
        let pa = rule_a.body.items[i];
        if (pa.unused || pa.kind != TokenKind.Property || pa.body.items.len == 0) {
            i += 1;
            continue;
        }
        let sig_a = propertySignature(allocator, pa)?;
        defer { unsafe { allocator.free(sig_a); } }
        let name_a = pa.propertyName();

        let j: usize = 0;
        while (j < rule_b.body.items.len) {
            let pb = rule_b.body.items[j];
            if (pb.unused || pb.kind != TokenKind.Property || pb.body.items.len == 0) {
                j += 1;
                continue;
            }
            if (strEq(name_a, pb.propertyName())) {
                let sig_b = propertySignature(allocator, pb)?;
                defer { unsafe { allocator.free(sig_b); } }
                if (strEq(sig_a, sig_b)) {
                    // Verify no intervening rule conflicts with moving this property
                    let movable = true;
                    let m = idx_a + 1;
                    while (m < idx_b) {
                        if (!tokens[m].unused) {
                            let ok_move = canMovePropertyAcross(name_a, sig_a, tokens[m], allocator)?;
                            if (!ok_move) {
                                movable = false;
                                break;
                            }
                        }
                        m += 1;
                    }
                    if (movable) {
                        shared.append(allocator, SharedPropertyPair{
                            idx_a: i,
                            idx_b: j,
                            byte_len: sig_a.len + 1,
                        })?;
                        break;
                    }
                }
            }
            j += 1;
        }
        i += 1;
    }

    return shared;
}

// ---------------------------------------------------------------------------
// Restructure Rules (mirrors lib/optimizer/level-2/restructure.js)
// Extracts shared declarations from pairs of rules into a combined rule
// whenever doing so strictly reduces serialized byte size without breaking cascade.
// ---------------------------------------------------------------------------
pub fn restructureRules(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
    context: *CleanCssContext,
): bool! {
    if (!context.options.level.level2.restructure_rules) return false;
    let compat = context.options.compatibility.selectors;
    let changed = false;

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

        let j = i + 1;
        while (j < tokens.items.len) {
            if (tokens.items[j].unused) {
                j += 1;
                continue;
            }
            if (tokens.items[j].kind != TokenKind.Rule) {
                break;
            }
            if (!areScopesMergeable(tokens.items[j].scopes.items, compat)) {
                j += 1;
                continue;
            }
            if (tokens.items[i].scopes.items.len + tokens.items[j].scopes.items.len > compat.merge_limit) {
                j += 1;
                continue;
            }

            // Skip if selectors already overlap (handled by selector merging / reduction)
            if (rulesOverlap(tokens.items[i].scopes.items, tokens.items[j].scopes.items)) {
                j += 1;
                continue;
            }

            let shared = findSharedProperties(
                allocator,
                tokens.items[i],
                tokens.items[j],
                tokens.items,
                i,
                j,
            )?;
            defer shared.deinit(allocator);

            if (shared.items.len == 0) {
                j += 1;
                continue;
            }

            // Calculate byte savings vs cost of new combined rule header
            let saved_bytes: usize = 0;
            let k: usize = 0;
            while (k < shared.items.len) {
                saved_bytes += shared.items[k].byte_len;
                k += 1;
            }

            let scopes_a_key = serializeScopesKey(allocator, tokens.items[i].scopes.items)?;
            defer { unsafe { allocator.free(scopes_a_key); } }
            let scopes_b_key = serializeScopesKey(allocator, tokens.items[j].scopes.items)?;
            defer { unsafe { allocator.free(scopes_b_key); } }

            // Overhead of adding a new rule "selA,selB{}" unless one of the rules becomes completely empty
            let a_emptied = shared.items.len == countActiveProperties(tokens.items[i].body.items);
            let b_emptied = shared.items.len == countActiveProperties(tokens.items[j].body.items);

            let overhead: usize = if (a_emptied && b_emptied)
                0
            else if (a_emptied)
                scopes_b_key.len + 1
            else if (b_emptied)
                scopes_a_key.len + 1
            else
                scopes_a_key.len + scopes_b_key.len + 3;

            if (saved_bytes > overhead) {
                // Build combined rule with shared properties
                let combined = CssToken.initContainer(TokenKind.Rule, tokens.items[i].meta);
                errdefer combined.deinit(allocator);

                let sa: usize = 0;
                while (sa < tokens.items[i].scopes.items.len) {
                    combined.scopes.append(allocator, tokens.items[i].scopes.items[sa].clone(allocator)?)?;
                    sa += 1;
                }
                let sb: usize = 0;
                while (sb < tokens.items[j].scopes.items.len) {
                    combined.scopes.append(allocator, tokens.items[j].scopes.items[sb].clone(allocator)?)?;
                    sb += 1;
                }
                sortRuleScopes(*combined.scopes, context.options.level.level1.selectors_sorting_method);

                let p: usize = 0;
                while (p < shared.items.len) {
                    let pair = shared.items[p];
                    let pclone = tokens.items[i].body.items[pair.idx_a].clone(allocator)?;
                    combined.body.append(allocator, pclone)?;
                    tokens.items[i].body.items[pair.idx_a].unused = true;
                    tokens.items[j].body.items[pair.idx_b].unused = true;
                    p += 1;
                }

                compactUnusedTokens(allocator, *tokens.items[i].body);
                compactUnusedTokens(allocator, *tokens.items[j].body);

                if (tokens.items[i].body.items.len == 0) {
                    tokens.items[i].unused = true;
                }
                if (tokens.items[j].body.items.len == 0) {
                    tokens.items[j].unused = true;
                }

                // Insert combined rule right before rule[i]
                tokens.insert(allocator, i, combined)?;
                changed = true;
                break;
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

fn countActiveProperties(body: []const CssToken): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < body.len) {
        if (!body[i].unused && body[i].kind == TokenKind.Property) {
            count += 1;
        }
        i += 1;
    }
    return count;
}
