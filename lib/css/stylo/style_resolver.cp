// lib/css/stylo/style_resolver.cp
// Servo Stylo-inspired CSS Stylesheet Parser, Cascade Resolver & Subtree Styler
// Supports @layer, !important, @media (min-width/max-width), --custom-props, var(), inline styles
// Zero external dependencies, Pure CP

import { OwnedBytes, ManagedVec } from "cap:col";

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
    container_cond: []const u8 = "",
    scope_root_sel: []const u8 = "",
    scope_limit_sel: []const u8 = "",
}

pub struct CustomPropertyEntry {
    name: []const u8 = "",
    value: []const u8 = "",
}

pub struct CustomPropMap {
    entries: ManagedVec<CustomPropertyEntry>,

    static fn init(): CustomPropMap {
        return CustomPropMap{
            entries: ManagedVec<CustomPropertyEntry>{
                alloc: undefined,
                buf: &.{},
                len: 0,
                items: &.{},
            },
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.alloc = allocator;
        _.entries.deinit();
    }

    fn cloneFrom(*_, allocator: std.mem.Allocator, parent: *const CustomPropMap)! {
        _.entries.alloc = allocator;
        _.entries.clearRetainingCapacity();
        let i: usize = 0;
        while (i < parent.entries.items.len) : (i += 1) {
            _.entries.push(parent.entries.items[i]) catch return error.OutOfMemory;
        }
    }

    fn set(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8)! {
        _.entries.alloc = allocator;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                _.entries.items[i].value = value;
                return;
            }
        }
        _.entries.push(CustomPropertyEntry{ name: name, value: value }) catch return error.OutOfMemory;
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

fn sr_startsWithIgnoreCase(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return sr_eqlIgnoreCase(s[0..prefix.len], prefix);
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
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();

    let i: usize = 0;
    let in_q: u8 = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (in_q != 0) {
            out.appendByte(c) catch return error.OutOfMemory;
            if (c == '\\' && i + 1 < raw.len) {
                i += 1;
                out.appendByte(raw[i]) catch return error.OutOfMemory;
            } else if (c == in_q) {
                in_q = 0;
            }
            i += 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            in_q = c;
            out.appendByte(c) catch return error.OutOfMemory;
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
            out.appendByte(' ') catch return error.OutOfMemory;
            continue;
        }
        out.appendByte(c) catch return error.OutOfMemory;
        i += 1;
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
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
    let list = ManagedVec<StyleDeclaration>.init(allocator);
    errdefer list.deinit();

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
                list.push(decl) catch return error.OutOfMemory;
            }
            start = i + 1;
        }
    }
    const owned = unsafe { allocator.alloc(StyleDeclaration, list.items.len) }?;
    @memcpy(owned, list.items);
    list.deinit();
    return owned;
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
// Conditional Rule Evaluators: @supports, @container, @scope
// ============================================================================

fn sr_isSupportedPropertyName(name: []const u8): bool {
    if (sr_isCustomProp(name)) return true;
    if (sr_eqlIgnoreCase(name, "display") || sr_eqlIgnoreCase(name, "position") ||
        sr_eqlIgnoreCase(name, "top") || sr_eqlIgnoreCase(name, "right") ||
        sr_eqlIgnoreCase(name, "bottom") || sr_eqlIgnoreCase(name, "left") ||
        sr_eqlIgnoreCase(name, "z-index") || sr_eqlIgnoreCase(name, "box-sizing") ||
        sr_eqlIgnoreCase(name, "width") || sr_eqlIgnoreCase(name, "height") ||
        sr_eqlIgnoreCase(name, "min-width") || sr_eqlIgnoreCase(name, "min-height") ||
        sr_eqlIgnoreCase(name, "max-width") || sr_eqlIgnoreCase(name, "max-height") ||
        sr_eqlIgnoreCase(name, "inline-size") || sr_eqlIgnoreCase(name, "block-size") ||
        sr_eqlIgnoreCase(name, "aspect-ratio") || sr_eqlIgnoreCase(name, "margin") ||
        sr_eqlIgnoreCase(name, "margin-top") || sr_eqlIgnoreCase(name, "margin-right") ||
        sr_eqlIgnoreCase(name, "margin-bottom") || sr_eqlIgnoreCase(name, "margin-left") ||
        sr_eqlIgnoreCase(name, "margin-inline-start") || sr_eqlIgnoreCase(name, "margin-inline-end") ||
        sr_eqlIgnoreCase(name, "margin-block-start") || sr_eqlIgnoreCase(name, "margin-block-end") ||
        sr_eqlIgnoreCase(name, "padding") || sr_eqlIgnoreCase(name, "padding-top") ||
        sr_eqlIgnoreCase(name, "padding-right") || sr_eqlIgnoreCase(name, "padding-bottom") ||
        sr_eqlIgnoreCase(name, "padding-left") || sr_eqlIgnoreCase(name, "padding-inline-start") ||
        sr_eqlIgnoreCase(name, "padding-inline-end") || sr_eqlIgnoreCase(name, "padding-block-start") ||
        sr_eqlIgnoreCase(name, "padding-block-end") || sr_eqlIgnoreCase(name, "inset-inline-start") ||
        sr_eqlIgnoreCase(name, "inset-inline-end") || sr_eqlIgnoreCase(name, "inset-block-start") ||
        sr_eqlIgnoreCase(name, "inset-block-end"))
    {
        return true;
    }
    if (sr_eqlIgnoreCase(name, "border") || sr_eqlIgnoreCase(name, "border-width") ||
        sr_eqlIgnoreCase(name, "border-top-width") || sr_eqlIgnoreCase(name, "border-right-width") ||
        sr_eqlIgnoreCase(name, "border-bottom-width") || sr_eqlIgnoreCase(name, "border-left-width") ||
        sr_eqlIgnoreCase(name, "border-style") || sr_eqlIgnoreCase(name, "border-color") ||
        sr_eqlIgnoreCase(name, "border-top-color") || sr_eqlIgnoreCase(name, "border-right-color") ||
        sr_eqlIgnoreCase(name, "border-bottom-color") || sr_eqlIgnoreCase(name, "border-left-color") ||
        sr_eqlIgnoreCase(name, "border-radius") || sr_eqlIgnoreCase(name, "border-collapse") ||
        sr_eqlIgnoreCase(name, "border-spacing") || sr_eqlIgnoreCase(name, "outline") ||
        sr_eqlIgnoreCase(name, "outline-width") || sr_eqlIgnoreCase(name, "outline-style") ||
        sr_eqlIgnoreCase(name, "outline-color") || sr_eqlIgnoreCase(name, "outline-offset"))
    {
        return true;
    }
    if (sr_eqlIgnoreCase(name, "flex") || sr_eqlIgnoreCase(name, "flex-direction") ||
        sr_eqlIgnoreCase(name, "flex-wrap") || sr_eqlIgnoreCase(name, "flex-grow") ||
        sr_eqlIgnoreCase(name, "flex-shrink") || sr_eqlIgnoreCase(name, "flex-basis") ||
        sr_eqlIgnoreCase(name, "justify-content") || sr_eqlIgnoreCase(name, "align-items") ||
        sr_eqlIgnoreCase(name, "align-self") || sr_eqlIgnoreCase(name, "order") ||
        sr_eqlIgnoreCase(name, "gap") || sr_eqlIgnoreCase(name, "row-gap") ||
        sr_eqlIgnoreCase(name, "column-gap") || sr_eqlIgnoreCase(name, "grid-template-columns") ||
        sr_eqlIgnoreCase(name, "grid-template-rows") || sr_eqlIgnoreCase(name, "grid-auto-flow"))
    {
        return true;
    }
    if (sr_eqlIgnoreCase(name, "color") || sr_eqlIgnoreCase(name, "background") ||
        sr_eqlIgnoreCase(name, "background-color") || sr_eqlIgnoreCase(name, "opacity") ||
        sr_eqlIgnoreCase(name, "visibility") || sr_eqlIgnoreCase(name, "overflow") ||
        sr_eqlIgnoreCase(name, "overflow-x") || sr_eqlIgnoreCase(name, "overflow-y") ||
        sr_eqlIgnoreCase(name, "float") || sr_eqlIgnoreCase(name, "clear") ||
        sr_eqlIgnoreCase(name, "direction") || sr_eqlIgnoreCase(name, "writing-mode") ||
        sr_eqlIgnoreCase(name, "font-size") || sr_eqlIgnoreCase(name, "font-weight") ||
        sr_eqlIgnoreCase(name, "font-style") || sr_eqlIgnoreCase(name, "font-family") ||
        sr_eqlIgnoreCase(name, "line-height") || sr_eqlIgnoreCase(name, "text-align") ||
        sr_eqlIgnoreCase(name, "white-space") || sr_eqlIgnoreCase(name, "letter-spacing") ||
        sr_eqlIgnoreCase(name, "word-spacing") || sr_eqlIgnoreCase(name, "text-indent") ||
        sr_eqlIgnoreCase(name, "text-transform") || sr_eqlIgnoreCase(name, "unicode-bidi") ||
        sr_eqlIgnoreCase(name, "vertical-align") || sr_eqlIgnoreCase(name, "text-decoration") ||
        sr_eqlIgnoreCase(name, "text-decoration-line") || sr_eqlIgnoreCase(name, "text-decoration-style") ||
        sr_eqlIgnoreCase(name, "text-decoration-color") || sr_eqlIgnoreCase(name, "word-break") ||
        sr_eqlIgnoreCase(name, "overflow-wrap") || sr_eqlIgnoreCase(name, "word-wrap") ||
        sr_eqlIgnoreCase(name, "text-overflow") || sr_eqlIgnoreCase(name, "list-style-type") ||
        sr_eqlIgnoreCase(name, "list-style-position") || sr_eqlIgnoreCase(name, "table-layout") ||
        sr_eqlIgnoreCase(name, "caption-side") || sr_eqlIgnoreCase(name, "empty-cells"))
    {
        return true;
    }
    if (sr_eqlIgnoreCase(name, "mix-blend-mode") || sr_eqlIgnoreCase(name, "isolation") ||
        sr_eqlIgnoreCase(name, "filter") || sr_eqlIgnoreCase(name, "backdrop-filter") ||
        sr_eqlIgnoreCase(name, "clip-path") || sr_eqlIgnoreCase(name, "mask") ||
        sr_eqlIgnoreCase(name, "-webkit-mask") || sr_eqlIgnoreCase(name, "mask-image") ||
        sr_eqlIgnoreCase(name, "transform") || sr_eqlIgnoreCase(name, "box-shadow") ||
        sr_eqlIgnoreCase(name, "pointer-events") || sr_eqlIgnoreCase(name, "cursor") ||
        sr_eqlIgnoreCase(name, "contain") || sr_eqlIgnoreCase(name, "will-change") ||
        sr_eqlIgnoreCase(name, "scrollbar-width") || sr_eqlIgnoreCase(name, "scrollbar-gutter") ||
        sr_eqlIgnoreCase(name, "content") || sr_eqlIgnoreCase(name, "counter-reset") ||
        sr_eqlIgnoreCase(name, "counter-increment") || sr_eqlIgnoreCase(name, "container-type") ||
        sr_eqlIgnoreCase(name, "container-name") || sr_eqlIgnoreCase(name, "container"))
    {
        return true;
    }
    return false;
}

fn sr_isSupportedDeclaration(prop: []const u8, val: []const u8): bool {
    if (prop.len == 0 || val.len == 0) return false;
    if (!sr_isSupportedPropertyName(prop)) return false;
    if (sr_isCustomProp(prop)) return true;
    if (sr_eqlIgnoreCase(prop, "display")) {
        return sr_eqlIgnoreCase(val, "inline") || sr_eqlIgnoreCase(val, "block") ||
            sr_eqlIgnoreCase(val, "inline-block") || sr_eqlIgnoreCase(val, "flex") ||
            sr_eqlIgnoreCase(val, "inline-flex") || sr_eqlIgnoreCase(val, "grid") ||
            sr_eqlIgnoreCase(val, "inline-grid") || sr_eqlIgnoreCase(val, "table") ||
            sr_eqlIgnoreCase(val, "table-row") || sr_eqlIgnoreCase(val, "table-cell") ||
            sr_eqlIgnoreCase(val, "list-item") || sr_eqlIgnoreCase(val, "contents") ||
            sr_eqlIgnoreCase(val, "none") || sr_eqlIgnoreCase(val, "flow-root");
    }
    return true;
}

fn sr_isWordBoundary(c: u8): bool {
    return sr_isSpace(c) || c == '(' || c == ')';
}

fn sr_findTopLevelKeyword(s: []const u8, kw: []const u8): usize? {
    let depth: i32 = 0;
    let in_q: u8 = 0;
    let i: usize = 0;
    while (i + kw.len <= s.len) : (i += 1) {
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
            depth += 1;
            continue;
        }
        if (ch == ')') {
            if (depth > 0) depth -= 1;
            continue;
        }
        if (depth == 0 && sr_eqlIgnoreCase(s[i .. i + kw.len], kw)) {
            const left_ok = (i == 0) || sr_isWordBoundary(s[i - 1]);
            const right_ok = (i + kw.len == s.len) || sr_isWordBoundary(s[i + kw.len]);
            if (left_ok && right_ok) {
                return i;
            }
        }
    }
    return null;
}

fn sr_evalSupportsDepth(raw: []const u8, depth: u8): bool {
    if (depth >= 16) return false;
    let s = sr_trim(raw);
    if (s.len == 0) return false;

    // Strip redundant outer parentheses if they wrap the entire expression
    while (s.len >= 2 && s[0] == '(' && sr_findMatchingParen(s, 0) == s.len - 1) {
        const inner = sr_trim(s[1 .. s.len - 1]);
        // If inner is a single declaration `(prop: val)` without top-level `and`/`or`/`not` or nested `(` at start
        if (sr_findTopLevelKeyword(inner, "or") == null &&
            sr_findTopLevelKeyword(inner, "and") == null &&
            !sr_startsWithIgnoreCase(inner, "not ") &&
            !sr_startsWithIgnoreCase(inner, "not(") &&
            !sr_startsWithIgnoreCase(inner, "selector(") &&
            (inner.len == 0 || inner[0] != '('))
        {
            if (decl := sr_parseSingleDeclaration(inner)) {
                return sr_isSupportedDeclaration(decl.name, decl.value);
            }
            return false;
        }
        s = inner;
    }

    // 1. Lowest precedence: `or`
    if (or_pos := sr_findTopLevelKeyword(s, "or")) {
        const lhs = sr_trim(s[0..or_pos]);
        const rhs = sr_trim(s[or_pos + 2 ..]);
        if (lhs.len == 0 || rhs.len == 0) return false;
        return sr_evalSupportsDepth(lhs, depth + 1) || sr_evalSupportsDepth(rhs, depth + 1);
    }

    // 2. Next precedence: `and`
    if (and_pos := sr_findTopLevelKeyword(s, "and")) {
        const lhs = sr_trim(s[0..and_pos]);
        const rhs = sr_trim(s[and_pos + 3 ..]);
        if (lhs.len == 0 || rhs.len == 0) return false;
        return sr_evalSupportsDepth(lhs, depth + 1) && sr_evalSupportsDepth(rhs, depth + 1);
    }

    // 3. Unary `not`
    if (s.len > 3 && sr_startsWithIgnoreCase(s, "not") && sr_isWordBoundary(s[3])) {
        const rest = sr_trim(s[3..]);
        if (rest.len == 0) return false;
        return !sr_evalSupportsDepth(rest, depth + 1);
    }

    // 4. `selector(...)`
    if (s.len > 10 && sr_startsWithIgnoreCase(s, "selector(") && s[s.len - 1] == ')') {
        const sel = sr_trim(s[9 .. s.len - 1]);
        if (sel.len == 0) return false;
        // Validate non-empty well-formed selector (no unmatched brackets/parens)
        let p_d: i32 = 0;
        let b_d: i32 = 0;
        let si: usize = 0;
        while (si < sel.len) : (si += 1) {
            if (sel[si] == '(') p_d += 1;
            else if (sel[si] == ')') {
                p_d -= 1;
                if (p_d < 0) return false;
            } else if (sel[si] == '[') b_d += 1;
            else if (sel[si] == ']') {
                b_d -= 1;
                if (b_d < 0) return false;
            }
        }
        return p_d == 0 && b_d == 0;
    }

    // 5. Bare declaration fallback
    if (decl := sr_parseSingleDeclaration(s)) {
        return sr_isSupportedDeclaration(decl.name, decl.value);
    }
    return false;
}

/// Evaluate a CSS `@supports` condition string.
/// Supports `not`, `and`, `or`, nested parentheses, `(prop: val)` checks, and `selector(...)`.
pub fn evalSupportsCondition(cond: []const u8): bool {
    let s = sr_trim(cond);
    if (s.len >= 9 && sr_startsWithIgnoreCase(s, "@supports")) {
        s = sr_trim(s[9..]);
    }
    if (s.len == 0) return false;
    return sr_evalSupportsDepth(s, 0);
}

fn sr_parseContainerNumber(raw: []const u8): f32? {
    const t = sr_trim(raw);
    if (t.len == 0) return null;
    // Handle ratio `W / H`
    let slash_pos: usize = t.len;
    let i: usize = 0;
    while (i < t.len) : (i += 1) {
        if (t[i] == '/') {
            slash_pos = i;
            break;
        }
    }
    if (slash_pos < t.len) {
        const w_s = sr_trim(t[0..slash_pos]);
        const h_s = sr_trim(t[slash_pos + 1 ..]);
        const w = std.fmt.parseFloat(f32, w_s) catch return null;
        const h = std.fmt.parseFloat(f32, h_s) catch return null;
        if (h == 0.0) return null;
        return w / h;
    }
    return std.fmt.parseFloat(f32, t) catch null;
}

fn sr_parseContainerFeatureVal(feat: []const u8, width_px: f32, height_px: f32): f32? {
    const f = sr_trim(feat);
    if (sr_eqlIgnoreCase(f, "width") || sr_eqlIgnoreCase(f, "inline-size")) return width_px;
    if (sr_eqlIgnoreCase(f, "height") || sr_eqlIgnoreCase(f, "block-size")) return height_px;
    if (sr_eqlIgnoreCase(f, "aspect-ratio")) {
        if (height_px <= 0.0) return null;
        return width_px / height_px;
    }
    return null;
}

fn sr_compareOp(lhs: f32, op_kind: u8, rhs: f32): bool {
    if (op_kind == 1) return lhs > rhs;
    if (op_kind == 2) return lhs < rhs;
    if (op_kind == 3) return lhs >= rhs;
    if (op_kind == 4) return lhs <= rhs;
    if (op_kind == 5) {
        const diff = lhs - rhs;
        const abs_d = if (diff < 0.0) -diff else diff;
        return abs_d < 0.01;
    }
    return false;
}

fn sr_parseContainerRhs(raw: []const u8, is_ratio: bool): f32? {
    if (is_ratio) return sr_parseContainerNumber(raw);
    const default_ctx = StyleContext{};
    if (px := resolveLengthPx(raw, &default_ctx, 16.0)) return px;
    return sr_parseContainerNumber(raw);
}

fn sr_evalContainerAtom(atom_raw: []const u8, width_px: f32, height_px: f32): bool {
    const s = sr_trim(atom_raw);
    if (s.len == 0) return false;

    // 1. Colon syntax: `min-width: 400px`, `max-height: 600px`, `aspect-ratio: 16/9`
    let colon_pos: usize = s.len;
    let ci: usize = 0;
    while (ci < s.len) : (ci += 1) {
        if (s[ci] == ':') {
            colon_pos = ci;
            break;
        }
    }
    if (colon_pos < s.len) {
        const prop = sr_trim(s[0..colon_pos]);
        const val_s = sr_trim(s[colon_pos + 1 ..]);
        if (sr_eqlIgnoreCase(prop, "min-aspect-ratio")) {
            if (height_px <= 0.0) return false;
            if (rhs := sr_parseContainerNumber(val_s)) return (width_px / height_px) >= rhs - 0.0001;
            return false;
        }
        if (sr_eqlIgnoreCase(prop, "max-aspect-ratio")) {
            if (height_px <= 0.0) return false;
            if (rhs := sr_parseContainerNumber(val_s)) return (width_px / height_px) <= rhs + 0.0001;
            return false;
        }
        if (sr_eqlIgnoreCase(prop, "aspect-ratio")) {
            if (height_px <= 0.0) return false;
            if (rhs := sr_parseContainerNumber(val_s)) return sr_compareOp(width_px / height_px, 5, rhs);
            return false;
        }
        const rhs_opt = sr_parseContainerRhs(val_s, false);
        if (rhs_opt == null) return false;
        const rhs = rhs_opt.?;
        if (sr_eqlIgnoreCase(prop, "min-width") || sr_eqlIgnoreCase(prop, "min-inline-size")) return width_px >= rhs;
        if (sr_eqlIgnoreCase(prop, "max-width") || sr_eqlIgnoreCase(prop, "max-inline-size")) return width_px <= rhs;
        if (sr_eqlIgnoreCase(prop, "width") || sr_eqlIgnoreCase(prop, "inline-size")) return sr_compareOp(width_px, 5, rhs);
        if (sr_eqlIgnoreCase(prop, "min-height") || sr_eqlIgnoreCase(prop, "min-block-size")) return height_px >= rhs;
        if (sr_eqlIgnoreCase(prop, "max-height") || sr_eqlIgnoreCase(prop, "max-block-size")) return height_px <= rhs;
        if (sr_eqlIgnoreCase(prop, "height") || sr_eqlIgnoreCase(prop, "block-size")) return sr_compareOp(height_px, 5, rhs);
        return false;
    }

    // 2. Range syntax: `width > 400px`, `300px <= width <= 600px`, `aspect-ratio >= 16/9`
    let op_positions: [2]usize = [0, 0];
    let op_lens: [2]usize = [0, 0];
    let op_kinds: [2]u8 = [0, 0]; // 1=>, 2=<, 3=>=, 4=<=, 5==
    let op_count: usize = 0;
    let i: usize = 0;
    while (i < s.len && op_count < 2) : (i += 1) {
        if (s[i] == '>') {
            op_positions[op_count] = i;
            if (i + 1 < s.len && s[i + 1] == '=') {
                op_lens[op_count] = 2;
                op_kinds[op_count] = 3;
                i += 1;
            } else {
                op_lens[op_count] = 1;
                op_kinds[op_count] = 1;
            }
            op_count += 1;
        } else if (s[i] == '<') {
            op_positions[op_count] = i;
            if (i + 1 < s.len && s[i + 1] == '=') {
                op_lens[op_count] = 2;
                op_kinds[op_count] = 4;
                i += 1;
            } else {
                op_lens[op_count] = 1;
                op_kinds[op_count] = 2;
            }
            op_count += 1;
        } else if (s[i] == '=') {
            op_positions[op_count] = i;
            op_lens[op_count] = 1;
            op_kinds[op_count] = 5;
            op_count += 1;
        }
    }
    if (op_count == 0) return false;

    if (op_count == 2) {
        // Double-bounded range: `lo OP1 feature OP2 hi`
        const s_lo = sr_trim(s[0..op_positions[0]]);
        const s_mid = sr_trim(s[op_positions[0] + op_lens[0] .. op_positions[1]]);
        const s_hi = sr_trim(s[op_positions[1] + op_lens[1] ..]);
        const is_ratio = sr_eqlIgnoreCase(s_mid, "aspect-ratio");
        const mid_v = sr_parseContainerFeatureVal(s_mid, width_px, height_px);
        const lo_v = sr_parseContainerRhs(s_lo, is_ratio);
        const hi_v = sr_parseContainerRhs(s_hi, is_ratio);
        if (mid_v == null || lo_v == null || hi_v == null) return false;
        return sr_compareOp(lo_v.?, op_kinds[0], mid_v.?) && sr_compareOp(mid_v.?, op_kinds[1], hi_v.?);
    }

    // Single range: `lhs OP rhs`
    const lhs_s = sr_trim(s[0..op_positions[0]]);
    const rhs_s = sr_trim(s[op_positions[0] + op_lens[0] ..]);
    if (lv := sr_parseContainerFeatureVal(lhs_s, width_px, height_px)) {
        const is_ratio = sr_eqlIgnoreCase(lhs_s, "aspect-ratio");
        if (rv := sr_parseContainerRhs(rhs_s, is_ratio)) {
            return sr_compareOp(lv, op_kinds[0], rv);
        }
        return false;
    }
    if (rv := sr_parseContainerFeatureVal(rhs_s, width_px, height_px)) {
        const is_ratio = sr_eqlIgnoreCase(rhs_s, "aspect-ratio");
        if (lv := sr_parseContainerRhs(lhs_s, is_ratio)) {
            return sr_compareOp(lv, op_kinds[0], rv);
        }
        return false;
    }
    return false;
}

fn sr_evalContainerDepth(raw: []const u8, width_px: f32, height_px: f32, depth: u8): bool {
    if (depth >= 16) return false;
    let s = sr_trim(raw);
    if (s.len == 0) return false;

    // Strip optional container name before first '(' (e.g. `sidebar (min-width: 400px)`)
    if (s[0] != '(' && !sr_startsWithIgnoreCase(s, "not ") && !sr_startsWithIgnoreCase(s, "not(")) {
        let p0: usize = 0;
        while (p0 < s.len && s[p0] != '(' && !sr_isSpace(s[p0])) : (p0 += 1) {}
        const prefix = s[0..p0];
        const rest = sr_trim(s[p0..]);
        if (rest.len > 0 && (rest[0] == '(' || sr_startsWithIgnoreCase(rest, "not ")) &&
            !sr_eqlIgnoreCase(prefix, "width") && !sr_eqlIgnoreCase(prefix, "height") &&
            !sr_eqlIgnoreCase(prefix, "inline-size") && !sr_eqlIgnoreCase(prefix, "block-size") &&
            !sr_eqlIgnoreCase(prefix, "aspect-ratio") && !sr_eqlIgnoreCase(prefix, "min-width") &&
            !sr_eqlIgnoreCase(prefix, "max-width") && !sr_eqlIgnoreCase(prefix, "min-height") &&
            !sr_eqlIgnoreCase(prefix, "max-height"))
        {
            s = rest;
        }
    }

    // Strip redundant outer parens
    while (s.len >= 2 && s[0] == '(' && sr_findMatchingParen(s, 0) == s.len - 1) {
        const inner = sr_trim(s[1 .. s.len - 1]);
        if (sr_findTopLevelKeyword(inner, "or") == null &&
            sr_findTopLevelKeyword(inner, "and") == null &&
            !sr_startsWithIgnoreCase(inner, "not ") &&
            !sr_startsWithIgnoreCase(inner, "not(") &&
            (inner.len == 0 || inner[0] != '('))
        {
            return sr_evalContainerAtom(inner, width_px, height_px);
        }
        s = inner;
    }

    // 1. `or`
    if (or_pos := sr_findTopLevelKeyword(s, "or")) {
        const lhs = sr_trim(s[0..or_pos]);
        const rhs = sr_trim(s[or_pos + 2 ..]);
        if (lhs.len == 0 || rhs.len == 0) return false;
        return sr_evalContainerDepth(lhs, width_px, height_px, depth + 1) ||
            sr_evalContainerDepth(rhs, width_px, height_px, depth + 1);
    }

    // 2. `and`
    if (and_pos := sr_findTopLevelKeyword(s, "and")) {
        const lhs = sr_trim(s[0..and_pos]);
        const rhs = sr_trim(s[and_pos + 3 ..]);
        if (lhs.len == 0 || rhs.len == 0) return false;
        return sr_evalContainerDepth(lhs, width_px, height_px, depth + 1) &&
            sr_evalContainerDepth(rhs, width_px, height_px, depth + 1);
    }

    // 3. `not`
    if (s.len > 3 && sr_startsWithIgnoreCase(s, "not") && sr_isWordBoundary(s[3])) {
        const rest = sr_trim(s[3..]);
        if (rest.len == 0) return false;
        return !sr_evalContainerDepth(rest, width_px, height_px, depth + 1);
    }

    return sr_evalContainerAtom(s, width_px, height_px);
}

/// Evaluate a CSS `@container` size query condition against `(width_px, height_px)`.
/// Supports `min-width`, `max-width`, `min-height`, `max-height`, `width`/`height` range operators
/// (`>`, `<`, `>=`, `<=`, `=`), `aspect-ratio`, `and`, `or`, `not`, and nested parentheses.
pub fn evalContainerCondition(cond: []const u8, width_px: f32, height_px: f32): bool {
    let s = sr_trim(cond);
    if (s.len >= 10 && sr_startsWithIgnoreCase(s, "@container")) {
        s = sr_trim(s[10..]);
    }
    if (s.len == 0) return false;
    return sr_evalContainerDepth(s, width_px, height_px, 0);
}

/// Check whether `handle` falls within `@scope (<scope_root_sel>) to (<scope_limit_sel>)` bounds.
/// Walks upward from `handle` (inclusive): returns `false` if a node matching `scope_limit_sel`
/// is encountered before `scope_root_sel`, and `true` once a node matching `scope_root_sel` is found.
pub fn matchesScopeBounds(
    view: *const ElementView,
    handle: ElementHandle,
    scope_root_sel: []const u8,
    scope_limit_sel: []const u8,
    bloom: (*const AncestorBloomFilter)?,
): bool {
    const root_sel = sr_trim(scope_root_sel);
    const limit_sel = sr_trim(scope_limit_sel);
    if (root_sel.len == 0 && limit_sel.len == 0) return true;

    let cur = handle;
    let steps: usize = 0;
    while (cur != NULL_ELEMENT && steps < 512) : (steps += 1) {
        if (view.isElement(cur)) {
            if (limit_sel.len > 0 && SelectorMatcher.matchesSingle(view, cur, limit_sel, null)) {
                return false;
            }
            if (root_sel.len > 0) {
                const cur_bloom: (*const AncestorBloomFilter)? = if (cur == handle) bloom else null;
                if (SelectorMatcher.matchesSingle(view, cur, root_sel, cur_bloom)) {
                    return true;
                }
            }
        }
        cur = view.parentOf(cur);
    }
    return root_sel.len == 0;
}

struct ScopeBoundsParsed {
    root_sel: []const u8 = "",
    limit_sel: []const u8 = "",
}

fn sr_parseScopePrelude(prelude: []const u8): ScopeBoundsParsed {
    let res = ScopeBoundsParsed{};
    const s = sr_trim(prelude);
    if (s.len == 0) return res;
    let i: usize = 0;
    if (s[i] == '(') {
        const close = sr_findMatchingParen(s, i);
        if (close < s.len) {
            res.root_sel = sr_trim(s[i + 1 .. close]);
            i = close + 1;
        }
    }
    while (i < s.len && sr_isSpace(s[i])) : (i += 1) {}
    if (i + 2 <= s.len && sr_startsWithIgnoreCase(s[i..], "to")) {
        const after_to = sr_trim(s[i + 2 ..]);
        if (after_to.len >= 2 && after_to[0] == '(') {
            const close2 = sr_findMatchingParen(after_to, 0);
            if (close2 < after_to.len) {
                res.limit_sel = sr_trim(after_to[1..close2]);
            }
        }
    }
    return res;
}

// ============================================================================
// Public StyleResolver
// ============================================================================

pub struct StyleResolver {
    allocator: std.mem.Allocator,
    rules: ManagedVec<StyleRule>,
    decl_storage: ManagedVec<[]StyleDeclaration>,
    owned_buffers: ManagedVec<[]u8>,
    layer_names: ManagedVec<[]const u8>,
    rule_tree: RuleTree,
    next_source_order: u32 = 1,

    static fn init(allocator: std.mem.Allocator): StyleResolver! {
        const rt = RuleTree.init(allocator)?;
        return StyleResolver{
            allocator: allocator,
            rules: ManagedVec<StyleRule>.init(allocator),
            decl_storage: ManagedVec<[]StyleDeclaration>.init(allocator),
            owned_buffers: ManagedVec<[]u8>.init(allocator),
            layer_names: ManagedVec<[]const u8>.init(allocator),
            rule_tree: rt,
            next_source_order: 1,
        };
    }

    fn deinit(*_) {
        _.rule_tree.deinit();
        _.rules.deinit();
        for (decls of _.decl_storage.items) {
            unsafe {
                _.allocator.free(decls);
            }
        }
        _.decl_storage.deinit();
        for (buf of _.owned_buffers.items) {
            unsafe {
                _.allocator.free(buf);
            }
        }
        _.owned_buffers.deinit();
        _.layer_names.deinit();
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
        _.layer_names.push(name) catch return error.OutOfMemory;
        return id;
    }

    fn addStylesheet(*_, css_text: []const u8, origin: CascadeOrigin)! {
        if (css_text.len == 0) return;
        const cleaned = sr_stripComments(_.allocator, css_text)?;
        _.owned_buffers.push(cleaned) catch return error.OutOfMemory;
        _.parseBlockScoped(cleaned, origin, UNLAYERED_ORDER, -1.0, -1.0, "", "", "")?;
    }

    fn parseBlock(
        *_,
        css: []const u8,
        origin: CascadeOrigin,
        current_layer: u16,
        min_w: f32,
        max_w: f32,
    )! {
        _.parseBlockScoped(css, origin, current_layer, min_w, max_w, "", "", "")?;
    }

    fn parseBlockScoped(
        *_,
        css: []const u8,
        origin: CascadeOrigin,
        current_layer: u16,
        min_w: f32,
        max_w: f32,
        container_cond: []const u8,
        scope_root_sel: []const u8,
        scope_limit_sel: []const u8,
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
                        _.parseBlockScoped(inner, origin, layer_id, min_w, max_w, container_cond, scope_root_sel, scope_limit_sel)?;
                    } else if (sr_eqlIgnoreCase(at_name, "media")) {
                        const mb = sr_parseMediaBounds(prelude, min_w, max_w);
                        _.parseBlockScoped(inner, origin, current_layer, mb.min_w, mb.max_w, container_cond, scope_root_sel, scope_limit_sel)?;
                    } else if (sr_eqlIgnoreCase(at_name, "supports")) {
                        if (evalSupportsCondition(prelude)) {
                            _.parseBlockScoped(inner, origin, current_layer, min_w, max_w, container_cond, scope_root_sel, scope_limit_sel)?;
                        }
                    } else if (sr_eqlIgnoreCase(at_name, "container")) {
                        _.parseBlockScoped(inner, origin, current_layer, min_w, max_w, prelude, scope_root_sel, scope_limit_sel)?;
                    } else if (sr_eqlIgnoreCase(at_name, "scope")) {
                        const sb = sr_parseScopePrelude(prelude);
                        _.parseBlockScoped(inner, origin, current_layer, min_w, max_w, container_cond, sb.root_sel, sb.limit_sel)?;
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
                _.decl_storage.push(decls) catch return error.OutOfMemory;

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
                                _.rules.push(StyleRule{
                                    selector_text: single_sel,
                                    declarations: decls,
                                    origin: origin,
                                    layer_id: current_layer,
                                    source_order: order,
                                    specificity: spec,
                                    min_width_px: min_w,
                                    max_width_px: max_w,
                                    container_cond: container_cond,
                                    scope_root_sel: scope_root_sel,
                                    scope_limit_sel: scope_limit_sel,
                                }) catch return error.OutOfMemory;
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
        let matched = ManagedVec<StyleRuleRef>.init(_.allocator);
        defer matched.deinit();

        let r_idx: usize = 0;
        while (r_idx < _.rules.items.len) : (r_idx += 1) {
            const rule = _.rules.items[r_idx];
            if (rule.min_width_px >= 0.0 && ctx.viewport_w < rule.min_width_px) continue;
            if (rule.max_width_px >= 0.0 && ctx.viewport_w > rule.max_width_px) continue;
            if (rule.container_cond.len > 0 && !evalContainerCondition(rule.container_cond, ctx.container_w, ctx.container_h)) continue;
            if ((rule.scope_root_sel.len > 0 || rule.scope_limit_sel.len > 0) &&
                !matchesScopeBounds(view, handle, rule.scope_root_sel, rule.scope_limit_sel, bloom))
            {
                continue;
            }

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
                matched.push(StyleRuleRef{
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
                }) catch return error.OutOfMemory;
            }
            if (has_important) {
                matched.push(StyleRuleRef{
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
                }) catch return error.OutOfMemory;
            }
        }

        // 3. Sort matched rules by CascadePriority and insert into prefix-sharing RuleTree
        sr_sortRuleRefs(matched.items);
        const rule_node_id = _.rule_tree.insertOrderedChain(matched.items)?;

        let chain_list = ManagedVec<StyleRuleRef>.init(_.allocator);
        defer chain_list.deinit();
        if (matched.items.len > 0) {
            chain_list.ensureUnusedCapacity(matched.items.len) catch return error.OutOfMemory;
            let fill_i: usize = 0;
            while (fill_i < matched.items.len) : (fill_i += 1) {
                chain_list.appendAssumeCapacity(StyleRuleRef{});
            }
            const collected_n = _.rule_tree.collectChain(rule_node_id, chain_list.items);
            chain_list.len = collected_n;
            chain_list.items = chain_list.buf[0..collected_n];
        }

        // 4. Parse inline style declarations (if any)
        let inline_decls: []StyleDeclaration = [];
        let has_inline = false;
        if (inline_style.len > 0) {
            inline_decls = sr_parseDeclarations(_.allocator, inline_style)?;
            has_inline = true;
        }
        defer {
            if (has_inline) {
                unsafe {
                    _.allocator.free(inline_decls);
                }
            }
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
