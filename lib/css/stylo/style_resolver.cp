// lib/css/stylo/style_resolver.cp
// Servo Stylo-inspired CSS Stylesheet Parser, Cascade Resolver & Subtree Styler
// Supports @layer, !important, @media (min-width/max-width), --custom-props, var(), inline styles
// Zero external dependencies, Pure CP

import {
    ElementHandle,
    NULL_ELEMENT,
    AncestorBloomFilter,
    ElementView,
} from "./element_view.cp";

import {
    UNLAYERED_ORDER,
    CascadeOrigin,
    CascadePriority,
    StyleRuleRef,
    RuleTree,
} from "./rule_tree.cp";

import {
    StyleContext,
    ComputedValues,
    resolveLengthPx,
} from "./computed_values.cp";

import {
    SelectorMatcher,
} from "./selector_matcher.cp";

pub struct StyleDeclaration {
    name: []const u8 = "",
    value: []const u8 = "",
    important: bool = false,
}

pub struct StyleRule {
    selector_text: []const u8 = "",
    declarations: []const StyleDeclaration = [],
    origin: CascadeOrigin = .Author,
    layer_id: u16 = UNLAYERED_ORDER,
    source_order: u32 = 0,
    specificity: u32 = 0,
    min_width_px: f32 = -1.0,
    max_width_px: f32 = -1.0,
}

pub struct CustomPropertyEntry {
    name: []const u8 = "",
    value: []const u8 = "",
}

pub struct CustomPropMap {
    entries: std.ArrayListUnmanaged(CustomPropertyEntry) = .empty,

    static fn init(): CustomPropMap {
        return CustomPropMap{ entries: .empty };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    fn cloneFrom(*_, allocator: std.mem.Allocator, parent: *const CustomPropMap)! {
        _.entries.clearRetainingCapacity();
        let i: usize = 0;
        while (i < parent.entries.items.len) : (i += 1) {
            _.entries.append(allocator, parent.entries.items[i])?;
        }
    }

    fn set(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8)! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                _.entries.items[i].value = value;
                return;
            }
        }
        _.entries.append(allocator, CustomPropertyEntry{ name: name, value: value })?;
    }

    fn get(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                return _.entries.items[i].value;
            }
        }
        return null;
    }
}

struct MediaBounds {
    min_w: f32 = -1.0,
    max_w: f32 = -1.0,
}

// ============================================================================
// Internal Helpers (prefixed sr_)
// ============================================================================

fn sr_isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

fn sr_toLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn sr_trim(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && sr_isSpace(s[start])) : (start += 1) {}
    while (end > start && sr_isSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn sr_eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (sr_toLower(a[i]) != sr_toLower(b[i])) return false;
    }
    return true;
}

fn sr_isCustomProp(name: []const u8): bool {
    return name.len >= 2 && name[0] == '-' && name[1] == '-';
}

fn sr_isPriorityPrepassProp(name: []const u8): bool {
    return sr_eqlIgnoreCase(name, "direction") ||
        sr_eqlIgnoreCase(name, "writing-mode") ||
        sr_eqlIgnoreCase(name, "font-size");
}

fn sr_stripComments(allocator: std.mem.Allocator, raw: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    let in_q: u8 = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (in_q != 0) {
            out.append(allocator, c)?;
            if (c == '\\' && i + 1 < raw.len) {
                i += 1;
                out.append(allocator, raw[i])?;
            } else if (c == in_q) {
                in_q = 0;
            }
            i += 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            in_q = c;
            out.append(allocator, c)?;
            i += 1;
            continue;
        }
        if (c == '/' && i + 1 < raw.len && raw[i + 1] == '*') {
            i += 2;
            while (i + 1 < raw.len && !(raw[i] == '*' && raw[i + 1] == '/')) : (i += 1) {}
            if (i + 1 < raw.len) {
                i += 2;
            } else {
                i = raw.len;
            }
            out.append(allocator, ' ')?;
            continue;
        }
        out.append(allocator, c)?;
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

fn sr_findMatchingBrace(s: []const u8, open_pos: usize): usize {
    let depth: i32 = 0;
    let in_q: u8 = 0;
    let i = open_pos;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (in_q != 0) {
            if (c == '\\' && i + 1 < s.len) {
                i += 1;
            } else if (c == in_q) {
                in_q = 0;
            }
            continue;
        }
        if (c == '"' || c == '\'') {
            in_q = c;
            continue;
        }
        if (c == '{') {
            depth += 1;
        } else if (c == '}') {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return s.len;
}

fn sr_findMatchingParen(s: []const u8, open_pos: usize): usize {
    let depth: i32 = 0;
    let in_q: u8 = 0;
    let i = open_pos;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (in_q != 0) {
            if (c == '\\' && i + 1 < s.len) {
                i += 1;
            } else if (c == in_q) {
                in_q = 0;
            }
            continue;
        }
        if (c == '"' || c == '\'') {
            in_q = c;
            continue;
        }
        if (c == '(') {
            depth += 1;
        } else if (c == ')') {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return s.len;
}

fn sr_parseSingleDeclaration(raw: []const u8): StyleDeclaration? {
    const trimmed = sr_trim(raw);
    if (trimmed.len == 0) return null;

    // Find first ':' outside quotes
    let colon_pos: usize = trimmed.len;
    let i: usize = 0;
    let in_q: u8 = 0;
    while (i < trimmed.len) : (i += 1) {
        const c = trimmed[i];
        if (in_q != 0) {
            if (c == '\\' && i + 1 < trimmed.len) {
                i += 1;
            } else if (c == in_q) {
                in_q = 0;
            }
            continue;
        }
        if (c == '"' || c == '\'') {
            in_q = c;
            continue;
        }
        if (c == ':') {
            colon_pos = i;
            break;
        }
    }
    if (colon_pos == 0 || colon_pos >= trimmed.len) return null;

    const name = sr_trim(trimmed[0..colon_pos]);
    if (name.len == 0) return null;

    let val = sr_trim(trimmed[colon_pos + 1 .. trimmed.len]);
    let important = false;

    // Detect trailing !important (case-insensitive, optional spaces after '!')
    if (val.len >= 10) {
        // Scan backwards from end for "important"
        const suffix_len: usize = 9;
        const tail = val[val.len - suffix_len .. val.len];
        if (sr_eqlIgnoreCase(tail, "important")) {
            let bang_pos = val.len - suffix_len;
            while (bang_pos > 0 && sr_isSpace(val[bang_pos - 1])) : (bang_pos -= 1) {}
            if (bang_pos > 0 && val[bang_pos - 1] == '!') {
                important = true;
                val = sr_trim(val[0 .. bang_pos - 1]);
            }
        }
    }

    if (val.len == 0) return null;
    return StyleDeclaration{ name: name, value: val, important: important };
}

fn sr_parseDeclarations(allocator: std.mem.Allocator, block: []const u8): ([]StyleDeclaration)! {
    let list: std.ArrayListUnmanaged(StyleDeclaration) = .empty;
    errdefer list.deinit(allocator);

    let start: usize = 0;
    let i: usize = 0;
    let p_depth: i32 = 0;
    let in_q: u8 = 0;

    while (i <= block.len) : (i += 1) {
        let is_sep = (i == block.len);
        if (!is_sep) {
            const c = block[i];
            if (in_q != 0) {
                if (c == '\\' && i + 1 < block.len) {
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
            } else if (c == ';' && p_depth == 0) {
                is_sep = true;
            }
        }
        if (is_sep) {
            if (decl := sr_parseSingleDeclaration(block[start..i])) {
                list.append(allocator, decl)?;
            }
            start = i + 1;
        }
    }
    return list.toOwnedSlice(allocator);
}

fn sr_parseMediaBounds(cond: []const u8, outer_min: f32, outer_max: f32): MediaBounds {
    let res = MediaBounds{ min_w: outer_min, max_w: outer_max };
    const default_ctx = StyleContext{};
    let i: usize = 0;
    while (i < cond.len) : (i += 1) {
        if (cond[i] == '(') {
            const close = sr_findMatchingParen(cond, i);
            if (close < cond.len) {
                const feat = sr_trim(cond[i + 1 .. close]);
                if (decl := sr_parseSingleDeclaration(feat)) {
                    if (sr_eqlIgnoreCase(decl.name, "min-width")) {
                        if (px := resolveLengthPx(decl.value, &default_ctx, 16.0)) {
                            if (res.min_w < 0.0 || px > res.min_w) {
                                res.min_w = px;
                            }
                        }
                    } else if (sr_eqlIgnoreCase(decl.name, "max-width")) {
                        if (px := resolveLengthPx(decl.value, &default_ctx, 16.0)) {
                            if (res.max_w < 0.0 || px < res.max_w) {
                                res.max_w = px;
                            }
                        }
                    }
                }
                i = close;
            }
        }
    }
    return res;
}

/// Expand `var(--name, fallback)` occurrences recursively into `out_buf`.
/// Returns a slice of `out_buf` if expansion occurred, or `val` directly if no `var(` is present.
fn sr_expandVarValue(
    val: []const u8,
    props: *const CustomPropMap,
    out_buf: []u8,
    depth: usize,
): []const u8 {
    if (depth >= 8 || val.len < 6) return val;

    // Fast path: check if "var(" exists
    let has_var = false;
    let scan: usize = 0;
    while (scan + 4 <= val.len) : (scan += 1) {
        if (sr_toLower(val[scan]) == 'v' &&
            sr_toLower(val[scan + 1]) == 'a' &&
            sr_toLower(val[scan + 2]) == 'r' &&
            val[scan + 3] == '(')
        {
            has_var = true;
            break;
        }
    }
    if (!has_var) return val;

    let pos: usize = 0;
    let i: usize = 0;
    while (i < val.len) {
        if (i + 4 <= val.len &&
            sr_toLower(val[i]) == 'v' &&
            sr_toLower(val[i + 1]) == 'a' &&
            sr_toLower(val[i + 2]) == 'r' &&
            val[i + 3] == '(')
        {
            const close = sr_findMatchingParen(val, i + 3);
            if (close < val.len) {
                const inside = val[i + 4 .. close];
                // Split inside at first top-level comma
                let comma_pos: usize = inside.len;
                let k: usize = 0;
                let pd: i32 = 0;
                while (k < inside.len) : (k += 1) {
                    if (inside[k] == '(') {
                        pd += 1;
                    } else if (inside[k] == ')') {
                        if (pd > 0) pd -= 1;
                    } else if (inside[k] == ',' && pd == 0) {
                        comma_pos = k;
                        break;
                    }
                }
                const var_name = sr_trim(inside[0..comma_pos]);
                const fallback = if (comma_pos < inside.len)
                    sr_trim(inside[comma_pos + 1 .. inside.len])
                else
                    "";

                let replacement: []const u8 = "";
                if (found := props.get(var_name)) {
                    replacement = found;
                } else {
                    replacement = fallback;
                }

                let sub_buf: [512]u8 = [0; 512];
                const resolved = sr_expandVarValue(replacement, props, sub_buf[0..], depth + 1);
                if (pos + resolved.len <= out_buf.len) {
                    @memcpy(out_buf[pos .. pos + resolved.len], resolved);
                    pos += resolved.len;
                }
                i = close + 1;
                continue;
            }
        }
        if (pos < out_buf.len) {
            out_buf[pos] = val[i];
            pos += 1;
        }
        i += 1;
    }
    return out_buf[0..pos];
}

fn sr_sortRuleRefs(refs: []StyleRuleRef) {
    let i: usize = 1;
    while (i < refs.len) : (i += 1) {
        const key = refs[i];
        const key_pack = key.priority.pack();
        let j = i;
        while (j > 0 && refs[j - 1].priority.pack() > key_pack) : (j -= 1) {
            refs[j] = refs[j - 1];
        }
        refs[j] = key;
    }
}

fn sr_applyFilteredDecls(
    cv: *ComputedValues,
    decls: []const StyleDeclaration,
    want_important: bool,
    want_prepass: bool,
    props: *const CustomPropMap,
    ctx: *const StyleContext,
    parent_style: (*const ComputedValues)?,
) {
    let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        const d = decls[i];
        if (d.important != want_important) continue;
        if (sr_isCustomProp(d.name)) continue;
        if (sr_isPriorityPrepassProp(d.name) != want_prepass) continue;
        let exp_buf: [512]u8 = [0; 512];
        const expanded = sr_expandVarValue(d.value, props, exp_buf[0..], 0);
        cv.applyDeclaration(d.name, expanded, ctx, parent_style);
    }
}

// ============================================================================
// Public StyleResolver
// ============================================================================

pub struct StyleResolver {
    allocator: std.mem.Allocator,
    rules: std.ArrayListUnmanaged(StyleRule) = .empty,
    decl_storage: std.ArrayListUnmanaged([]StyleDeclaration) = .empty,
    owned_buffers: std.ArrayListUnmanaged([]u8) = .empty,
    layer_names: std.ArrayListUnmanaged([]const u8) = .empty,
    rule_tree: RuleTree,
    next_source_order: u32 = 1,

    static fn init(allocator: std.mem.Allocator): StyleResolver! {
        const rt = RuleTree.init(allocator)?;
        return StyleResolver{
            allocator: allocator,
            rules: .empty,
            decl_storage: .empty,
            owned_buffers: .empty,
            layer_names: .empty,
            rule_tree: rt,
            next_source_order: 1,
        };
    }

    fn deinit(*_) {
        _.rule_tree.deinit();
        _.rules.deinit(_.allocator);
        for (decls of _.decl_storage.items) {
            _.allocator.free(decls);
        }
        _.decl_storage.deinit(_.allocator);
        for (buf of _.owned_buffers.items) {
            _.allocator.free(buf);
        }
        _.owned_buffers.deinit(_.allocator);
        _.layer_names.deinit(_.allocator);
    }

    fn ruleCount(): usize {
        return _.rules.items.len;
    }

    fn registerLayer(*_, raw_name: []const u8): u16! {
        const name = sr_trim(raw_name);
        if (name.len == 0) return UNLAYERED_ORDER;
        let i: usize = 0;
        while (i < _.layer_names.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.layer_names.items[i], name)) {
                return @intCast(i);
            }
        }
        const id: u16 = @intCast(_.layer_names.items.len);
        _.layer_names.append(_.allocator, name)?;
        return id;
    }

    fn addStylesheet(*_, css_text: []const u8, origin: CascadeOrigin)! {
        if (css_text.len == 0) return;
        const cleaned = sr_stripComments(_.allocator, css_text)?;
        _.owned_buffers.append(_.allocator, cleaned)?;
        _.parseBlock(cleaned, origin, UNLAYERED_ORDER, -1.0, -1.0)?;
    }

    fn parseBlock(
        *_,
        css: []const u8,
        origin: CascadeOrigin,
        current_layer: u16,
        min_w: f32,
        max_w: f32,
    )! {
        let i: usize = 0;
        const n = css.len;

        while (i < n) {
            while (i < n && sr_isSpace(css[i])) : (i += 1) {}
            if (i >= n) break;

            if (css[i] == '@') {
                // Parse at-rule
                const at_start = i + 1;
                let k = at_start;
                while (k < n && !sr_isSpace(css[k]) && css[k] != '{' && css[k] != ';') : (k += 1) {}
                const at_name = css[at_start..k];

                // Scan prelude until '{' or ';'
                const prelude_start = k;
                let p = k;
                let in_q: u8 = 0;
                while (p < n) : (p += 1) {
                    const ch = css[p];
                    if (in_q != 0) {
                        if (ch == '\\' && p + 1 < n) {
                            p += 1;
                        } else if (ch == in_q) {
                            in_q = 0;
                        }
                        continue;
                    }
                    if (ch == '"' || ch == '\'') {
                        in_q = ch;
                        continue;
                    }
                    if (ch == '{' || ch == ';') break;
                }

                const prelude = sr_trim(css[prelude_start..p]);

                if (p < n && css[p] == ';') {
                    // Statement at-rule (e.g. `@layer base, theme;`)
                    if (sr_eqlIgnoreCase(at_name, "layer")) {
                        let s_start: usize = 0;
                        let si: usize = 0;
                        while (si <= prelude.len) : (si += 1) {
                            if (si == prelude.len || prelude[si] == ',') {
                                const lname = sr_trim(prelude[s_start..si]);
                                if (lname.len > 0) {
                                    * = _.registerLayer(lname)?;
                                }
                                s_start = si + 1;
                            }
                        }
                    }
                    i = p + 1;
                    continue;
                }

                if (p < n && css[p] == '{') {
                    const close = sr_findMatchingBrace(css, p);
                    const inner = if (close < n) css[p + 1 .. close] else css[p + 1 .. n];
                    if (sr_eqlIgnoreCase(at_name, "layer")) {
                        let layer_id = current_layer;
                        if (prelude.len > 0) {
                            layer_id = _.registerLayer(prelude)?;
                        }
                        _.parseBlock(inner, origin, layer_id, min_w, max_w)?;
                    } else if (sr_eqlIgnoreCase(at_name, "media")) {
                        const mb = sr_parseMediaBounds(prelude, min_w, max_w);
                        _.parseBlock(inner, origin, current_layer, mb.min_w, mb.max_w)?;
                    }
                    i = if (close < n) close + 1 else n;
                    continue;
                }

                i = n;
                continue;
            }

            // Standard qualified style rule: selector_list { declarations }
            const sel_start = i;
            let brace_pos = i;
            let in_q: u8 = 0;
            while (brace_pos < n) : (brace_pos += 1) {
                const ch = css[brace_pos];
                if (in_q != 0) {
                    if (ch == '\\' && brace_pos + 1 < n) {
                        brace_pos += 1;
                    } else if (ch == in_q) {
                        in_q = 0;
                    }
                    continue;
                }
                if (ch == '"' || ch == '\'') {
                    in_q = ch;
                    continue;
                }
                if (ch == '{') break;
            }
            if (brace_pos >= n) break;

            const close_brace = sr_findMatchingBrace(css, brace_pos);
            const sel_list = sr_trim(css[sel_start..brace_pos]);
            const decl_block = if (close_brace < n)
                css[brace_pos + 1 .. close_brace]
            else
                css[brace_pos + 1 .. n];

            if (sel_list.len > 0) {
                const decls = sr_parseDeclarations(_.allocator, decl_block)?;
                _.decl_storage.append(_.allocator, decls)?;

                if (decls.len > 0) {
                    // Expand comma-separated selector list into individual StyleRules
                    let s_start: usize = 0;
                    let si: usize = 0;
                    let p_depth: i32 = 0;
                    let b_depth: i32 = 0;
                    let sq: u8 = 0;

                    while (si <= sel_list.len) : (si += 1) {
                        let is_sep = (si == sel_list.len);
                        if (!is_sep) {
                            const sc = sel_list[si];
                            if (sq != 0) {
                                if (sc == '\\' && si + 1 < sel_list.len) {
                                    si += 1;
                                } else if (sc == sq) {
                                    sq = 0;
                                }
                                continue;
                            }
                            if (sc == '"' || sc == '\'') {
                                sq = sc;
                            } else if (sc == '(') {
                                p_depth += 1;
                            } else if (sc == ')') {
                                if (p_depth > 0) p_depth -= 1;
                            } else if (sc == '[') {
                                b_depth += 1;
                            } else if (sc == ']') {
                                if (b_depth > 0) b_depth -= 1;
                            } else if (sc == ',' && p_depth == 0 && b_depth == 0) {
                                is_sep = true;
                            }
                        }
                        if (is_sep) {
                            const single_sel = sr_trim(sel_list[s_start..si]);
                            if (single_sel.len > 0) {
                                const spec = SelectorMatcher.computeSpecificity(single_sel);
                                const order = _.next_source_order;
                                _.next_source_order += 1;
                                _.rules.append(_.allocator, StyleRule{
                                    selector_text: single_sel,
                                    declarations: decls,
                                    origin: origin,
                                    layer_id: current_layer,
                                    source_order: order,
                                    specificity: spec,
                                    min_width_px: min_w,
                                    max_width_px: max_w,
                                })?;
                            }
                            s_start = si + 1;
                        }
                    }
                }
            }

            i = if (close_brace < n) close_brace + 1 else n;
        }
    }

    fn resolveElementWithProps(
        *_,
        view: *const ElementView,
        handle: ElementHandle,
        bloom: (*const AncestorBloomFilter)?,
        parent_style: (*const ComputedValues)?,
        parent_props: (*const CustomPropMap)?,
        inline_style: []const u8,
        ctx: *const StyleContext,
        out_props: *CustomPropMap,
    ): ComputedValues! {
        // 1. Inherit custom properties from parent
        if (pp := parent_props) {
            out_props.cloneFrom(_.allocator, pp)?;
        }

        // 2. Match stylesheet rules using SelectorMatcher + AncestorBloomFilter
        let matched: std.ArrayListUnmanaged(StyleRuleRef) = .empty;
        defer matched.deinit(_.allocator);

        let r_idx: usize = 0;
        while (r_idx < _.rules.items.len) : (r_idx += 1) {
            const rule = _.rules.items[r_idx];
            if (rule.min_width_px >= 0.0 && ctx.viewport_w < rule.min_width_px) continue;
            if (rule.max_width_px >= 0.0 && ctx.viewport_w > rule.max_width_px) continue;

            if (!SelectorMatcher.matchesSingle(view, handle, rule.selector_text, bloom)) {
                continue;
            }

            let has_normal = false;
            let has_important = false;
            let di: usize = 0;
            while (di < rule.declarations.len) : (di += 1) {
                if (rule.declarations[di].important) {
                    has_important = true;
                } else {
                    has_normal = true;
                }
            }

            if (has_normal) {
                matched.append(_.allocator, StyleRuleRef{
                    rule_id: @intCast(r_idx),
                    priority: CascadePriority.make(
                        rule.origin,
                        false,
                        rule.layer_id,
                        rule.specificity,
                        rule.source_order,
                    ),
                    layer_id: rule.layer_id,
                    important: false,
                })?;
            }
            if (has_important) {
                matched.append(_.allocator, StyleRuleRef{
                    rule_id: @intCast(r_idx),
                    priority: CascadePriority.make(
                        rule.origin,
                        true,
                        rule.layer_id,
                        rule.specificity,
                        rule.source_order,
                    ),
                    layer_id: rule.layer_id,
                    important: true,
                })?;
            }
        }

        // 3. Sort matched rules by CascadePriority and insert into prefix-sharing RuleTree
        sr_sortRuleRefs(matched.items);
        const rule_node_id = _.rule_tree.insertOrderedChain(matched.items)?;

        let chain_list: std.ArrayListUnmanaged(StyleRuleRef) = .empty;
        defer chain_list.deinit(_.allocator);
        if (matched.items.len > 0) {
            chain_list.resize(_.allocator, matched.items.len)?;
            const collected_n = _.rule_tree.collectChain(rule_node_id, chain_list.items);
            chain_list.items.len = collected_n;
        }

        // 4. Parse inline style declarations (if any)
        let inline_decls: []StyleDeclaration = [];
        let has_inline = false;
        if (inline_style.len > 0) {
            inline_decls = sr_parseDeclarations(_.allocator, inline_style)?;
            has_inline = true;
        }
        defer {
            if (has_inline) _.allocator.free(inline_decls);
        }

        // 5. Pass 1: Collect custom properties (--*) in cascade order
        //    Normal rules -> Normal inline -> !important rules -> !important inline
        let ci: usize = 0;
        while (ci < chain_list.items.len) : (ci += 1) {
            const rref = chain_list.items[ci];
            if (rref.important) continue;
            const rule = _.rules.items[@as(usize, rref.rule_id)];
            let di: usize = 0;
            while (di < rule.declarations.len) : (di += 1) {
                const d = rule.declarations[di];
                if (!d.important && sr_isCustomProp(d.name)) {
                    out_props.set(_.allocator, d.name, d.value)?;
                }
            }
        }
        if (has_inline) {
            let di: usize = 0;
            while (di < inline_decls.len) : (di += 1) {
                const d = inline_decls[di];
                if (!d.important && sr_isCustomProp(d.name)) {
                    out_props.set(_.allocator, d.name, d.value)?;
                }
            }
        }
        ci = 0;
        while (ci < chain_list.items.len) : (ci += 1) {
            const rref = chain_list.items[ci];
            if (!rref.important) continue;
            const rule = _.rules.items[@as(usize, rref.rule_id)];
            let di: usize = 0;
            while (di < rule.declarations.len) : (di += 1) {
                const d = rule.declarations[di];
                if (d.important && sr_isCustomProp(d.name)) {
                    out_props.set(_.allocator, d.name, d.value)?;
                }
            }
        }
        if (has_inline) {
            let di: usize = 0;
            while (di < inline_decls.len) : (di += 1) {
                const d = inline_decls[di];
                if (d.important && sr_isCustomProp(d.name)) {
                    out_props.set(_.allocator, d.name, d.value)?;
                }
            }
        }

        // 6. Initialize ComputedValues via Stylo inheritance
        let cv: ComputedValues = ComputedValues.initial();
        if (ps := parent_style) {
            cv = ComputedValues.inheritFrom(ps);
        }

        // 7. Pass 2a: Pre-pass for direction, writing-mode, font-size (so logical props & em use final values)
        ci = 0;
        while (ci < chain_list.items.len) : (ci += 1) {
            const rref = chain_list.items[ci];
            if (rref.important) continue;
            const rule = _.rules.items[@as(usize, rref.rule_id)];
            sr_applyFilteredDecls(&cv, rule.declarations, false, true, out_props, ctx, parent_style);
        }
        if (has_inline) {
            sr_applyFilteredDecls(&cv, inline_decls, false, true, out_props, ctx, parent_style);
        }
        ci = 0;
        while (ci < chain_list.items.len) : (ci += 1) {
            const rref = chain_list.items[ci];
            if (!rref.important) continue;
            const rule = _.rules.items[@as(usize, rref.rule_id)];
            sr_applyFilteredDecls(&cv, rule.declarations, true, true, out_props, ctx, parent_style);
        }
        if (has_inline) {
            sr_applyFilteredDecls(&cv, inline_decls, true, true, out_props, ctx, parent_style);
        }

        // 8. Pass 2b: Apply all remaining standard properties in cascade order
        ci = 0;
        while (ci < chain_list.items.len) : (ci += 1) {
            const rref = chain_list.items[ci];
            if (rref.important) continue;
            const rule = _.rules.items[@as(usize, rref.rule_id)];
            sr_applyFilteredDecls(&cv, rule.declarations, false, false, out_props, ctx, parent_style);
        }
        if (has_inline) {
            sr_applyFilteredDecls(&cv, inline_decls, false, false, out_props, ctx, parent_style);
        }
        ci = 0;
        while (ci < chain_list.items.len) : (ci += 1) {
            const rref = chain_list.items[ci];
            if (!rref.important) continue;
            const rule = _.rules.items[@as(usize, rref.rule_id)];
            sr_applyFilteredDecls(&cv, rule.declarations, true, false, out_props, ctx, parent_style);
        }
        if (has_inline) {
            sr_applyFilteredDecls(&cv, inline_decls, true, false, out_props, ctx, parent_style);
        }

        return cv;
    }

    /// Resolve the ComputedValues for a single element.
    fn resolveElement(
        *_,
        view: *const ElementView,
        handle: ElementHandle,
        bloom: (*const AncestorBloomFilter)?,
        parent_style: (*const ComputedValues)?,
        inline_style: []const u8,
        ctx: *const StyleContext,
    ): ComputedValues! {
        let local_props = CustomPropMap.init();
        defer local_props.deinit(_.allocator);
        return _.resolveElementWithProps(
            view,
            handle,
            bloom,
            parent_style,
            null,
            inline_style,
            ctx,
            &local_props,
        );
    }

    fn resolveSubtreeRecursive(
        *_,
        view: *const ElementView,
        el: ElementHandle,
        bloom: AncestorBloomFilter,
        parent_style: (*const ComputedValues)?,
        parent_props: (*const CustomPropMap)?,
        ctx: *const StyleContext,
        out_styles: []ComputedValues,
    )! {
        if (el == NULL_ELEMENT) return;

        if (!view.isElement(el)) {
            let child = view.firstChildOf(el);
            while (child != NULL_ELEMENT) : (child = view.nextSiblingOf(child)) {
                _.resolveSubtreeRecursive(view, child, bloom, parent_style, parent_props, ctx, out_styles)?;
            }
            return;
        }

        let inline_str: []const u8 = "";
        if (st := view.attr(el, "style")) {
            inline_str = st;
        }

        let my_props = CustomPropMap.init();
        defer my_props.deinit(_.allocator);

        const computed = _.resolveElementWithProps(
            view,
            el,
            &bloom,
            parent_style,
            parent_props,
            inline_str,
            ctx,
            &my_props,
        )?;

        const idx: usize = @as(usize, el);
        if (idx < out_styles.len) {
            out_styles[idx] = computed;
        }

        let child_bloom = bloom;
        view.pushToBloom(el, &child_bloom);

        let child_ctx = ctx.*;
        child_ctx.parent_font_size = computed.inherited_font.font_size_px;
        if (parent_style == null) {
            child_ctx.root_font_size = computed.inherited_font.font_size_px;
        }

        let child = view.firstChildOf(el);
        while (child != NULL_ELEMENT) : (child = view.nextSiblingOf(child)) {
            _.resolveSubtreeRecursive(
                view,
                child,
                child_bloom,
                &computed,
                &my_props,
                &child_ctx,
                out_styles,
            )?;
        }
    }

    /// Resolve styles for an entire DOM subtree starting at `root`, writing into `out_styles[handle]`.
    fn resolveSubtree(
        *_,
        view: *const ElementView,
        root: ElementHandle,
        ctx: *const StyleContext,
        out_styles: []ComputedValues,
    )! {
        if (root == NULL_ELEMENT) return;
        const empty_bloom = AncestorBloomFilter.empty();
        _.resolveSubtreeRecursive(view, root, empty_bloom, null, null, ctx, out_styles)?;
    }
}
