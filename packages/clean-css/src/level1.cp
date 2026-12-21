// clean-css/src/level1.cp — Level 0 & Level 1 optimizers (rules, selectors, comments, at-rules, properties)
// Mirrors level-0/optimize.js, level-1/optimize.js, tidy-rules.js, tidy-at-rule.js, tidy-block.js, sort-selectors.js
import { isSpace, isAlpha, isDigit, isAlnum, toLowerByte, strEq, eqIgnoreCase, startsWith, endsWith, trim } from "cap:ascii";
import {
    TokenKind,
    CssToken,
    deinitTokenList,
    startsWithIgnoreCase,
    standardCompare,
    naturalCompare,
    toLowerAlloc,
} from "./utils.cp";
import {
    CleanCssContext,
    CleanCssOptions,
    SelectorsSortingMethod,
    SpecialCommentsMode,
} from "./options.cp";
import {
    WrappedProperty,
    deinitWrappedList,
    wrapForOptimizing,
    restoreFromOptimizing,
} from "./property_ops.cp";
import {
    optimizeSingleValue,
    optimizeLevel1Property,
} from "./level1_values.cp";
const std = @import("std");

// ---------------------------------------------------------------------------
// Level 0 Optimizer (mirrors lib/optimizer/level-0/optimize.js)
// ---------------------------------------------------------------------------
pub fn level0Optimize(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
    context: *CleanCssContext,
)! {
    * = allocator;
    * = tokens;
    * = context;
}

// ---------------------------------------------------------------------------
// Level 1 Optimizer (mirrors lib/optimizer/level-1/optimize.js)
// ---------------------------------------------------------------------------
pub fn level1Optimize(
    allocator: std.mem.Allocator,
    tokens: *std.ArrayList(CssToken),
    context: *CleanCssContext,
)! {
    let l1 = context.options.level.level1;
    let charset_found = false;
    let first_charset_idx: usize? = null;

    let i: usize = 0;
    while (i < tokens.items.len) {
        let tok = *tokens.items[i];

        switch (tok.kind) {
            .Comment => {
                let keep = shouldKeepComment(tok.*, context);
                if (!keep) {
                    tok.unused = true;
                }
            }
            .AtRule => {
                if (l1.tidy_at_rules) {
                    let tidied = tidyAtRule(allocator, tok.value)?;
                    defer { unsafe { allocator.free(tidied); } }
                    tok.setValue(allocator, tidied)?;
                }
                if (l1.cleanup_charsets && startsWithIgnoreCase(tok.value, "@charset")) {
                    if (charset_found) {
                        tok.unused = true;
                    } else {
                        charset_found = true;
                        first_charset_idx = i;
                    }
                }
            }
            .AtRuleBlock => {
                if (l1.tidy_block_scopes && tok.scopes.items.len > 0) {
                    let tidied = tidyBlockScope(allocator, tok.scopes.items[0].value, context.options)?;
                    defer { unsafe { allocator.free(tidied); } }
                    tok.scopes.items[0].setValue(allocator, tidied)?;
                }
                optimizeDeclarationBody(allocator, *tok.body, context)?;
                if (l1.remove_empty && isBodyEmpty(tok.body.items)) {
                    tok.unused = true;
                }
            }
            .NestedBlock => {
                if (l1.tidy_block_scopes) {
                    let s: usize = 0;
                    while (s < tok.scopes.items.len) {
                        let tidied = tidyBlockScope(allocator, tok.scopes.items[s].value, context.options)?;
                        defer { unsafe { allocator.free(tidied); } }
                        tok.scopes.items[s].setValue(allocator, tidied)?;
                        s += 1;
                    }
                }
                level1Optimize(allocator, *tok.body, context)?;
                if (l1.remove_empty && isBlockBodyEmpty(tok.body.items)) {
                    tok.unused = true;
                }
            }
            .Rule => {
                if (l1.tidy_selectors) {
                    tidyRuleScopes(allocator, *tok.scopes, context.options)?;
                }
                sortRuleScopes(*tok.scopes, l1.selectors_sorting_method);
                optimizeDeclarationBody(allocator, *tok.body, context)?;
                if (l1.remove_empty && (tok.scopes.items.len == 0 || isBodyEmpty(tok.body.items))) {
                    tok.unused = true;
                }
            }
            else => {}
        }

        i += 1;
    }

    // Hoist first @charset to index 0 if cleanupCharsets is enabled
    if (l1.cleanup_charsets) {
        if (idx := first_charset_idx) {
            if (idx > 0 && idx < tokens.items.len && !tokens.items[idx].unused) {
                let charset_tok = tokens.orderedRemove(idx);
                tokens.insert(allocator, 0, charset_tok)?;
            }
        }
    }

    // Compact out unused tokens
    compactUnusedTokens(allocator, tokens);
}

fn shouldKeepComment(tok: CssToken, context: *CleanCssContext): bool {
    if (!tok.is_special_comment) {
        return false;
    }
    switch (context.options.level.level1.special_comments) {
        .None => { return false; }
        .All => { return true; }
        .FirstOnly => {
            if (context.special_comment_seen) {
                return false;
            }
            context.special_comment_seen = true;
            return true;
        }
    }
}

fn isBodyEmpty(body: []const CssToken): bool {
    let i: usize = 0;
    while (i < body.len) {
        if (!body[i].unused) return false;
        i += 1;
    }
    return true;
}

fn isBlockBodyEmpty(body: []const CssToken): bool {
    let i: usize = 0;
    while (i < body.len) {
        if (!body[i].unused) return false;
        i += 1;
    }
    return true;
}

pub fn compactUnusedTokens(allocator: std.mem.Allocator, tokens: *std.ArrayList(CssToken)) {
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    while (read_idx < tokens.items.len) {
        if (tokens.items[read_idx].unused) {
            tokens.items[read_idx].deinit(allocator);
        } else {
            if (write_idx != read_idx) {
                tokens.items[write_idx] = tokens.items[read_idx];
            }
            write_idx += 1;
        }
        read_idx += 1;
    }
    tokens.shrinkRetainingCapacity(write_idx);
}

// ---------------------------------------------------------------------------
// Optimize declarations inside a Rule or AtRuleBlock
// ---------------------------------------------------------------------------
fn optimizeDeclarationBody(
    allocator: std.mem.Allocator,
    body: *std.ArrayList(CssToken),
    context: *CleanCssContext,
)! {
    let include_hacks = context.options.compatibility.properties.ie_prefix_hack
        || context.options.compatibility.properties.ie_suffix_hack
        || context.options.compatibility.properties.ie_bang_hack;

    // Preserve non-property tokens (e.g. nested @top-center, raw blocks, special comments)
    let has_non_prop = false;
    let p: usize = 0;
    while (p < body.items.len) {
        if (body.items[p].kind != TokenKind.Property) {
            has_non_prop = true;
            break;
        }
        p += 1;
    }

    if (has_non_prop) {
        // Optimize each property token in-place to preserve interleaved raw/comment/margin-box tokens
        let i: usize = 0;
        while (i < body.items.len) {
            let item = *body.items[i];
            if (item.kind == TokenKind.Comment) {
                if (!shouldKeepComment(item.*, context)) {
                    item.unused = true;
                }
            } else if (item.kind == TokenKind.AtRuleBlock) {
                optimizeDeclarationBody(allocator, *item.body, context)?;
            } else if (item.kind == TokenKind.Property && item.body.items.len > 0) {
                let single_list = std.ArrayList(CssToken).empty;
                defer single_list.deinit(allocator);
                single_list.append(allocator, item.*)?;
                let wrapped = wrapForOptimizing(allocator, single_list.items, include_hacks)?;
                defer deinitWrappedList(allocator, *wrapped);
                if (wrapped.items.len > 0) {
                    optimizeWrappedProperty(allocator, *wrapped.items[0], context.options)?;
                    if (wrapped.items[0].unused) {
                        item.unused = true;
                    } else {
                        let rebuilt = std.ArrayList(CssToken).empty;
                        defer deinitTokenList(allocator, *rebuilt);
                        restoreFromOptimizing(allocator, wrapped.items, *rebuilt)?;
                        if (rebuilt.items.len > 0) {
                            item.deinit(allocator);
                            body.items[i] = rebuilt.items[0];
                            rebuilt.clearRetainingCapacity();
                        }
                    }
                }
            }
            i += 1;
        }
        compactUnusedTokens(allocator, body);
        return;
    }

    let wrapped = wrapForOptimizing(allocator, body.items, include_hacks)?;
    defer deinitWrappedList(allocator, *wrapped);

    let i: usize = 0;
    while (i < wrapped.items.len) {
        optimizeWrappedProperty(allocator, *wrapped.items[i], context.options)?;
        i += 1;
    }

    restoreFromOptimizing(allocator, wrapped.items, body)?;
}

fn optimizeWrappedProperty(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    options: CleanCssOptions,
)! {
    // Lowercase standard CSS property names (preserve custom property case: --MyVar)
    if (!prop.isCustomProperty()) {
        let lower_name = toLowerAlloc(allocator, prop.name)?;
        if (prop.owns_name && prop.name.len > 0) {
            unsafe { allocator.free(prop.name); }
        }
        prop.name = lower_name;
        prop.owns_name = true;
    }

    // Do not mangle custom property values
    if (prop.isCustomProperty()) {
        return;
    }

    // Optimize each value token
    let j: usize = 0;
    while (j < prop.values.items.len) {
        let old_v = prop.values.items[j];
        let new_v = optimizeSingleValue(allocator, prop.name, old_v, options)?;
        unsafe { allocator.free(old_v); }
        prop.values.items[j] = new_v;
        j += 1;
    }

    // Run property-specific Level 1 optimizers
    optimizeLevel1Property(allocator, prop, options)?;
}

// ---------------------------------------------------------------------------
// Tidy At-Rule (mirrors lib/optimizer/level-1/tidy-at-rule.js)
// ---------------------------------------------------------------------------
pub fn tidyAtRule(allocator: std.mem.Allocator, value: string): string! {
    let trimmed = trim(value);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let in_single = false;
    let in_double = false;
    let prev_space = false;
    let i: usize = 0;

    while (i < trimmed.len) {
        let ch = trimmed[i];
        if (in_single) {
            out.append(allocator, ch)?;
            if (ch == '\'') in_single = false;
            prev_space = false;
        } else if (in_double) {
            out.append(allocator, ch)?;
            if (ch == '"') in_double = false;
            prev_space = false;
        } else if (ch == '\'') {
            in_single = true;
            out.append(allocator, ch)?;
            prev_space = false;
        } else if (ch == '"') {
            in_double = true;
            out.append(allocator, ch)?;
            prev_space = false;
        } else if (isSpace(ch)) {
            if (!prev_space && out.items.len > 0) {
                out.append(allocator, ' ')?;
                prev_space = true;
            }
        } else {
            out.append(allocator, ch)?;
            prev_space = false;
        }
        i += 1;
    }

    return out.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// Tidy Block Scope (mirrors lib/optimizer/level-1/tidy-block.js)
// e.g. "@media  screen  and ( min-width : 600px )" -> "@media screen and (min-width:600px)"
// ---------------------------------------------------------------------------
pub fn tidyBlockScope(
    allocator: std.mem.Allocator,
    value: string,
    options: CleanCssOptions,
): string! {
    let trimmed = trim(value);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let in_single = false;
    let in_double = false;
    let prev_space = false;
    let paren_depth: i32 = 0;
    let i: usize = 0;

    while (i < trimmed.len) {
        let ch = trimmed[i];
        if (in_single) {
            out.append(allocator, ch)?;
            if (ch == '\'') in_single = false;
            prev_space = false;
        } else if (in_double) {
            out.append(allocator, ch)?;
            if (ch == '"') in_double = false;
            prev_space = false;
        } else if (ch == '\'') {
            in_single = true;
            out.append(allocator, ch)?;
            prev_space = false;
        } else if (ch == '"') {
            in_double = true;
            out.append(allocator, ch)?;
            prev_space = false;
        } else if (ch == '(') {
            paren_depth += 1;
            out.append(allocator, ch)?;
            prev_space = false;
        } else if (ch == ')') {
            if (paren_depth > 0) paren_depth -= 1;
            if (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
                * = out.pop();
            }
            out.append(allocator, ch)?;
            prev_space = false;
        } else if (ch == ':' && paren_depth > 0) {
            if (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
                * = out.pop();
            }
            out.append(allocator, ':')?;
            if (options.format.enabled && options.format.spaces.before_value) {
                out.append(allocator, ' ')?;
                prev_space = true;
            } else {
                prev_space = false;
            }
        } else if (isSpace(ch)) {
            if (!prev_space && out.items.len > 0) {
                let prev = out.items[out.items.len - 1];
                if (prev != '(' && !(prev == ':' && paren_depth > 0)) {
                    out.append(allocator, ' ')?;
                    prev_space = true;
                }
            }
        } else {
            out.append(allocator, ch)?;
            prev_space = false;
        }
        i += 1;
    }

    while (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
        * = out.pop();
    }
    return out.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// Tidy Rule Selectors (mirrors lib/optimizer/level-1/tidy-rules.js)
// ---------------------------------------------------------------------------
pub fn tidyRuleScopes(
    allocator: std.mem.Allocator,
    scopes: *std.ArrayList(CssToken),
    options: CleanCssOptions,
)! {
    let i: usize = 0;
    while (i < scopes.items.len) {
        let tidied = tidySingleSelector(allocator, scopes.items[i].value, options)?;
        defer { unsafe { allocator.free(tidied); } }
        scopes.items[i].setValue(allocator, tidied)?;
        i += 1;
    }

    // Deduplicate identical selectors within the same rule
    let write_idx: usize = 0;
    let r: usize = 0;
    while (r < scopes.items.len) {
        let cur_val = scopes.items[r].value;
        let is_dup = false;
        let prev: usize = 0;
        while (prev < write_idx) {
            if (strEq(scopes.items[prev].value, cur_val)) {
                is_dup = true;
                break;
            }
            prev += 1;
        }
        if (is_dup || cur_val.len == 0) {
            scopes.items[r].deinit(allocator);
        } else {
            if (write_idx != r) {
                scopes.items[write_idx] = scopes.items[r];
            }
            write_idx += 1;
        }
        r += 1;
    }
    scopes.shrinkRetainingCapacity(write_idx);
}

pub fn tidySingleSelector(
    allocator: std.mem.Allocator,
    raw: string,
    options: CleanCssOptions,
): string! {
    let trimmed = trim(raw);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let in_single = false;
    let in_double = false;
    let escaped = false;
    let in_bracket = false;
    let paren_depth: i32 = 0;
    let prev_space = false;
    let space_around_rel = options.format.enabled && options.format.spaces.around_selector_relation;
    let adj_space = options.compatibility.selectors.adjacent_space;

    let i: usize = 0;
    while (i < trimmed.len) {
        let ch = trimmed[i];
        if (escaped) {
            out.append(allocator, ch)?;
            escaped = false;
            prev_space = false;
            i += 1;
            continue;
        }
        if (ch == '\\') {
            out.append(allocator, ch)?;
            escaped = true;
            prev_space = false;
            i += 1;
            continue;
        }
        if (in_single) {
            out.append(allocator, ch)?;
            if (ch == '\'') in_single = false;
            prev_space = false;
            i += 1;
            continue;
        }
        if (in_double) {
            out.append(allocator, ch)?;
            if (ch == '"') in_double = false;
            prev_space = false;
            i += 1;
            continue;
        }
        if (ch == '\'') {
            in_single = true;
            out.append(allocator, ch)?;
            prev_space = false;
            i += 1;
            continue;
        }
        if (ch == '"') {
            in_double = true;
            out.append(allocator, ch)?;
            prev_space = false;
            i += 1;
            continue;
        }

        if (ch == '[') {
            in_bracket = true;
            out.append(allocator, ch)?;
            prev_space = false;
            i += 1;
            continue;
        }
        if (ch == ']') {
            in_bracket = false;
            if (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
                * = out.pop();
            }
            out.append(allocator, ch)?;
            prev_space = false;
            i += 1;
            continue;
        }

        if (ch == '(') {
            paren_depth += 1;
            out.append(allocator, ch)?;
            prev_space = false;
            i += 1;
            continue;
        }
        if (ch == ')') {
            if (paren_depth > 0) paren_depth -= 1;
            if (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
                * = out.pop();
            }
            out.append(allocator, ch)?;
            prev_space = false;
            i += 1;
            continue;
        }

        // Inside attribute selector [attr = "val"]: remove spaces around '='
        if (in_bracket) {
            if (isSpace(ch)) {
                // Skip whitespace around =, ~=, |=, ^=, $=, *= or right after '['
                if (out.items.len > 0) {
                    let prev = out.items[out.items.len - 1];
                    if (prev == '[' || prev == '=' || prev == '~' || prev == '|' || prev == '^' || prev == '$' || prev == '*') {
                        i += 1;
                        continue;
                    }
                }
                if (!prev_space) {
                    out.append(allocator, ' ')?;
                    prev_space = true;
                }
                i += 1;
                continue;
            }
            if ((ch == '=' || ch == '~' || ch == '|' || ch == '^' || ch == '$' || ch == '*')
                && out.items.len > 0 && out.items[out.items.len - 1] == ' ')
            {
                * = out.pop();
            }
            out.append(allocator, ch)?;
            prev_space = false;
            i += 1;
            continue;
        }

        // Combinators: '>', '+', '~' outside parens
        if (paren_depth == 0 && (ch == '>' || ch == '+' || ch == '~')) {
            if (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
                * = out.pop();
            }
            if (space_around_rel && out.items.len > 0) {
                out.append(allocator, ' ')?;
            }
            out.append(allocator, ch)?;
            if (space_around_rel || (ch == '+' && adj_space)) {
                out.append(allocator, ' ')?;
                prev_space = true;
            } else {
                prev_space = false;
            }
            // Skip trailing spaces after combinator
            while (i + 1 < trimmed.len && isSpace(trimmed[i + 1])) {
                i += 1;
            }
            i += 1;
            continue;
        }

        if (isSpace(ch)) {
            if (!prev_space && out.items.len > 0) {
                let prev = out.items[out.items.len - 1];
                if (prev != '(' && prev != ',') {
                    out.append(allocator, ' ')?;
                    prev_space = true;
                }
            }
            i += 1;
            continue;
        }

        out.append(allocator, ch)?;
        prev_space = false;
        i += 1;
    }

    while (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
        * = out.pop();
    }

    // Simplify "* + *" / "*.foo" -> ".foo" (when universal selector '*' precedes '.', '#', '[', ':')
    let res = out.toOwnedSlice(allocator)?;
    if (res.len >= 2 && res[0] == '*' && (res[1] == '.' || res[1] == '#' || res[1] == '[' || res[1] == ':')) {
        let stripped = unsafe { allocator.dupe(u8, res[1..]) }?;
        unsafe { allocator.free(res); }
        return stripped;
    }
    return res;
}

// ---------------------------------------------------------------------------
// Sort Rule Selectors (mirrors lib/optimizer/level-1/sort-selectors.js)
// ---------------------------------------------------------------------------
pub fn sortRuleScopes(scopes: *std.ArrayList(CssToken), method: SelectorsSortingMethod) {
    if (method == SelectorsSortingMethod.None || scopes.items.len <= 1) return;

    // Insertion sort (stable, fast for small selector lists)
    let i: usize = 1;
    while (i < scopes.items.len) {
        let key = scopes.items[i];
        let j = i;
        while (j > 0) {
            let cmp: i32 = if (method == SelectorsSortingMethod.Natural)
                naturalCompare(scopes.items[j - 1].value, key.value)
            else
                standardCompare(scopes.items[j - 1].value, key.value);
            if (cmp <= 0) break;
            scopes.items[j] = scopes.items[j - 1];
            j -= 1;
        }
        scopes.items[j] = key;
        i += 1;
    }
}
