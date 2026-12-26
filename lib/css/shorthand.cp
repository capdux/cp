// lib/css/shorthand.cp
// Pure Safe CP Strict-RAII CSS Shorthand Expansion & CSSOM Serialization Engine.
// Zero FFI, Zero unsafe, Zero raw allocator calls, 0-leak RAII ownership.
//
// Public API:
//   - CssLonghandPair, CssLonghandSlice, CssLonghandList
//   - getCssShorthandLonghands(prop) -> []const []const u8
//   - isCssShorthand(prop) -> bool
//   - expandCssShorthand(alloc, prop, val, out_pairs) -> bool!
//   - serializeCssShorthand(alloc, prop, longhands) -> OwnedBytes?!

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

// ============================================================================
// 1. Public RAII Types
// ============================================================================

/// Owned longhand property/value pair with deterministic RAII cleanup.
pub struct CssLonghandPair {
    pub prop: OwnedBytes,
    pub val: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator, prop: []const u8, val: []const u8): CssLonghandPair! {
        let p = OwnedBytes.fromSlice(alloc, prop)?;
        let v = OwnedBytes.fromSlice(alloc, val)?;
        return CssLonghandPair{
            prop: move p,
            val: move v,
        };
    }

    pub fn asSlice(): CssLonghandSlice {
        return CssLonghandSlice{
            prop: _.prop.asSlice(),
            val: _.val.asSlice(),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.prop.deinit();
        _.val.deinit();
    }
}

/// Zero-copy read-only longhand property/value pair for serialization input.
pub struct CssLonghandSlice {
    pub prop: []const u8,
    pub val: []const u8,
}

/// Growable RAII list of owned longhand property/value pairs.
pub struct CssLonghandList {
    pub items: ManagedVec<CssLonghandPair>,

    pub static fn init(alloc: std.mem.Allocator): CssLonghandList {
        return CssLonghandList{
            items: ManagedVec<CssLonghandPair>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            _.items.items[i].deinit();
        }
        _.items.deinit();
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            _.items.items[i].deinit();
        }
        _.items.clear();
    }

    pub fn count(): usize {
        return _.items.len;
    }

    pub fn at(idx: usize): (&CssLonghandPair)? {
        const slice = _.items.items;
        if (idx >= slice.len) return null;
        return &slice[idx];
    }

    pub fn sliceAt(idx: usize): CssLonghandSlice? {
        if (idx >= _.items.len) return null;
        return _.items.items[idx].asSlice();
    }

    pub fn find(prop: []const u8): ([]const u8)? {
        let i: usize = _.items.len;
        while (i > 0) {
            i -= 1;
            if (eqlCI(_.items.items[i].prop.asSlice(), prop)) {
                return _.items.items[i].val.asSlice();
            }
        }
        return null;
    }

    pub fn pushPair(*_, prop: []const u8, val: []const u8)! {
        let pair = CssLonghandPair.init(_.items.alloc, prop, val)?;
        _.items.reserve(1)?;
        _.items.appendAssumeCapacity(move pair);
    }

    pub fn toSlices(alloc: std.mem.Allocator): ManagedVec<CssLonghandSlice>! {
        let out = ManagedVec<CssLonghandSlice>.init(alloc);
        out.reserve(_.items.len)?;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            out.appendAssumeCapacity(_.items.items[i].asSlice());
        }
        return out;
    }
}

// ============================================================================
// 2. WPT CSSOM Shorthand -> Longhands Tables
// ============================================================================

const SH_EMPTY: [0][]const u8 = [];
const SH_MARGIN: [4][]const u8 = [ "margin-top", "margin-right", "margin-bottom", "margin-left" ];
const SH_PADDING: [4][]const u8 = [ "padding-top", "padding-right", "padding-bottom", "padding-left" ];
const SH_INSET: [4][]const u8 = [ "top", "right", "bottom", "left" ];
const SH_SCROLL_MARGIN: [4][]const u8 = [ "scroll-margin-top", "scroll-margin-right", "scroll-margin-bottom", "scroll-margin-left" ];
const SH_SCROLL_PADDING: [4][]const u8 = [ "scroll-padding-top", "scroll-padding-right", "scroll-padding-bottom", "scroll-padding-left" ];

const SH_MARGIN_BLOCK: [2][]const u8 = [ "margin-block-start", "margin-block-end" ];
const SH_MARGIN_INLINE: [2][]const u8 = [ "margin-inline-start", "margin-inline-end" ];
const SH_PADDING_BLOCK: [2][]const u8 = [ "padding-block-start", "padding-block-end" ];
const SH_PADDING_INLINE: [2][]const u8 = [ "padding-inline-start", "padding-inline-end" ];
const SH_INSET_BLOCK: [2][]const u8 = [ "inset-block-start", "inset-block-end" ];
const SH_INSET_INLINE: [2][]const u8 = [ "inset-inline-start", "inset-inline-end" ];
const SH_SCROLL_MARGIN_BLOCK: [2][]const u8 = [ "scroll-margin-block-start", "scroll-margin-block-end" ];
const SH_SCROLL_MARGIN_INLINE: [2][]const u8 = [ "scroll-margin-inline-start", "scroll-margin-inline-end" ];
const SH_SCROLL_PADDING_BLOCK: [2][]const u8 = [ "scroll-padding-block-start", "scroll-padding-block-end" ];
const SH_SCROLL_PADDING_INLINE: [2][]const u8 = [ "scroll-padding-inline-start", "scroll-padding-inline-end" ];

const SH_BORDER_WIDTH: [4][]const u8 = [ "border-top-width", "border-right-width", "border-bottom-width", "border-left-width" ];
const SH_BORDER_STYLE: [4][]const u8 = [ "border-top-style", "border-right-style", "border-bottom-style", "border-left-style" ];
const SH_BORDER_COLOR: [4][]const u8 = [ "border-top-color", "border-right-color", "border-bottom-color", "border-left-color" ];
const SH_BORDER: [17][]const u8 = [
    "border-top-width", "border-top-style", "border-top-color",
    "border-right-width", "border-right-style", "border-right-color",
    "border-bottom-width", "border-bottom-style", "border-bottom-color",
    "border-left-width", "border-left-style", "border-left-color",
    "border-image-source", "border-image-slice", "border-image-width", "border-image-outset", "border-image-repeat",
];
const SH_BORDER_TOP: [3][]const u8 = [ "border-top-width", "border-top-style", "border-top-color" ];
const SH_BORDER_RIGHT: [3][]const u8 = [ "border-right-width", "border-right-style", "border-right-color" ];
const SH_BORDER_BOTTOM: [3][]const u8 = [ "border-bottom-width", "border-bottom-style", "border-bottom-color" ];
const SH_BORDER_LEFT: [3][]const u8 = [ "border-left-width", "border-left-style", "border-left-color" ];
const SH_BORDER_RADIUS: [4][]const u8 = [ "border-top-left-radius", "border-top-right-radius", "border-bottom-right-radius", "border-bottom-left-radius" ];

const SH_BORDER_BLOCK_WIDTH: [2][]const u8 = [ "border-block-start-width", "border-block-end-width" ];
const SH_BORDER_BLOCK_STYLE: [2][]const u8 = [ "border-block-start-style", "border-block-end-style" ];
const SH_BORDER_BLOCK_COLOR: [2][]const u8 = [ "border-block-start-color", "border-block-end-color" ];
const SH_BORDER_INLINE_WIDTH: [2][]const u8 = [ "border-inline-start-width", "border-inline-end-width" ];
const SH_BORDER_INLINE_STYLE: [2][]const u8 = [ "border-inline-start-style", "border-inline-end-style" ];
const SH_BORDER_INLINE_COLOR: [2][]const u8 = [ "border-inline-start-color", "border-inline-end-color" ];
const SH_BORDER_BLOCK_START: [3][]const u8 = [ "border-block-start-width", "border-block-start-style", "border-block-start-color" ];
const SH_BORDER_BLOCK_END: [3][]const u8 = [ "border-block-end-width", "border-block-end-style", "border-block-end-color" ];
const SH_BORDER_INLINE_START: [3][]const u8 = [ "border-inline-start-width", "border-inline-start-style", "border-inline-start-color" ];
const SH_BORDER_INLINE_END: [3][]const u8 = [ "border-inline-end-width", "border-inline-end-style", "border-inline-end-color" ];
const SH_BORDER_BLOCK: [6][]const u8 = [
    "border-block-start-width", "border-block-start-style", "border-block-start-color",
    "border-block-end-width", "border-block-end-style", "border-block-end-color",
];
const SH_BORDER_INLINE: [6][]const u8 = [
    "border-inline-start-width", "border-inline-start-style", "border-inline-start-color",
    "border-inline-end-width", "border-inline-end-style", "border-inline-end-color",
];

const SH_OUTLINE: [3][]const u8 = [ "outline-color", "outline-style", "outline-width" ];
const SH_COLUMN_RULE: [3][]const u8 = [ "column-rule-width", "column-rule-style", "column-rule-color" ];
const SH_BACKGROUND: [8][]const u8 = [
    "background-image", "background-position", "background-size", "background-repeat",
    "background-attachment", "background-origin", "background-clip", "background-color",
];
const SH_FONT: [13][]const u8 = [
    "font-style", "font-variant-caps", "font-weight", "font-stretch", "font-size", "line-height", "font-family",
    "font-variant-ligatures", "font-variant-alternates", "font-variant-numeric",
    "font-variant-east-asian", "font-variant-position", "font-variant-emoji",
];
const SH_FLEX: [3][]const u8 = [ "flex-grow", "flex-shrink", "flex-basis" ];
const SH_FLEX_FLOW: [2][]const u8 = [ "flex-direction", "flex-wrap" ];
const SH_GAP: [2][]const u8 = [ "row-gap", "column-gap" ];
const SH_PLACE_CONTENT: [2][]const u8 = [ "align-content", "justify-content" ];
const SH_PLACE_ITEMS: [2][]const u8 = [ "align-items", "justify-items" ];
const SH_PLACE_SELF: [2][]const u8 = [ "align-self", "justify-self" ];
const SH_OVERFLOW: [2][]const u8 = [ "overflow-x", "overflow-y" ];
const SH_OVERSCROLL_BEHAVIOR: [2][]const u8 = [ "overscroll-behavior-x", "overscroll-behavior-y" ];
const SH_GRID_COLUMN: [2][]const u8 = [ "grid-column-start", "grid-column-end" ];
const SH_GRID_ROW: [2][]const u8 = [ "grid-row-start", "grid-row-end" ];
const SH_GRID_AREA: [4][]const u8 = [ "grid-row-start", "grid-column-start", "grid-row-end", "grid-column-end" ];
const SH_GRID_TEMPLATE: [3][]const u8 = [ "grid-template-rows", "grid-template-columns", "grid-template-areas" ];
const SH_GRID: [6][]const u8 = [
    "grid-template-rows", "grid-template-columns", "grid-template-areas",
    "grid-auto-flow", "grid-auto-rows", "grid-auto-columns",
];
const SH_TEXT_DECORATION: [4][]const u8 = [ "text-decoration-line", "text-decoration-style", "text-decoration-thickness", "text-decoration-color" ];
const SH_LIST_STYLE: [3][]const u8 = [ "list-style-position", "list-style-image", "list-style-type" ];
const SH_COLUMNS: [2][]const u8 = [ "column-width", "column-count" ];
const SH_ANIMATION: [8][]const u8 = [
    "animation-duration", "animation-timing-function", "animation-delay", "animation-iteration-count",
    "animation-direction", "animation-fill-mode", "animation-play-state", "animation-name",
];
const SH_TRANSITION: [5][]const u8 = [
    "transition-property", "transition-duration", "transition-timing-function", "transition-delay", "transition-behavior",
];
const SH_MASK: [8][]const u8 = [
    "mask-image", "mask-position", "mask-size", "mask-repeat",
    "mask-origin", "mask-clip", "mask-composite", "mask-mode",
];
const SH_CONTAINER: [2][]const u8 = [ "container-name", "container-type" ];

/// Returns the WPT CSSOM longhand property list for `prop` (ASCII case-insensitive).
/// Returns an empty slice when `prop` is not a supported CSS shorthand.
pub fn getCssShorthandLonghands(prop: []const u8): []const []const u8 {
    const p = trimWs(prop);
    if (p.len == 0) return SH_EMPTY[0..];
    if (eqlCI(p, "margin")) return SH_MARGIN[0..];
    if (eqlCI(p, "padding")) return SH_PADDING[0..];
    if (eqlCI(p, "inset")) return SH_INSET[0..];
    if (eqlCI(p, "scroll-margin")) return SH_SCROLL_MARGIN[0..];
    if (eqlCI(p, "scroll-padding")) return SH_SCROLL_PADDING[0..];
    if (eqlCI(p, "margin-block")) return SH_MARGIN_BLOCK[0..];
    if (eqlCI(p, "margin-inline")) return SH_MARGIN_INLINE[0..];
    if (eqlCI(p, "padding-block")) return SH_PADDING_BLOCK[0..];
    if (eqlCI(p, "padding-inline")) return SH_PADDING_INLINE[0..];
    if (eqlCI(p, "inset-block")) return SH_INSET_BLOCK[0..];
    if (eqlCI(p, "inset-inline")) return SH_INSET_INLINE[0..];
    if (eqlCI(p, "scroll-margin-block")) return SH_SCROLL_MARGIN_BLOCK[0..];
    if (eqlCI(p, "scroll-margin-inline")) return SH_SCROLL_MARGIN_INLINE[0..];
    if (eqlCI(p, "scroll-padding-block")) return SH_SCROLL_PADDING_BLOCK[0..];
    if (eqlCI(p, "scroll-padding-inline")) return SH_SCROLL_PADDING_INLINE[0..];
    if (eqlCI(p, "border-width")) return SH_BORDER_WIDTH[0..];
    if (eqlCI(p, "border-style")) return SH_BORDER_STYLE[0..];
    if (eqlCI(p, "border-color")) return SH_BORDER_COLOR[0..];
    if (eqlCI(p, "border")) return SH_BORDER[0..];
    if (eqlCI(p, "border-top")) return SH_BORDER_TOP[0..];
    if (eqlCI(p, "border-right")) return SH_BORDER_RIGHT[0..];
    if (eqlCI(p, "border-bottom")) return SH_BORDER_BOTTOM[0..];
    if (eqlCI(p, "border-left")) return SH_BORDER_LEFT[0..];
    if (eqlCI(p, "border-radius")) return SH_BORDER_RADIUS[0..];
    if (eqlCI(p, "border-block-width")) return SH_BORDER_BLOCK_WIDTH[0..];
    if (eqlCI(p, "border-block-style")) return SH_BORDER_BLOCK_STYLE[0..];
    if (eqlCI(p, "border-block-color")) return SH_BORDER_BLOCK_COLOR[0..];
    if (eqlCI(p, "border-inline-width")) return SH_BORDER_INLINE_WIDTH[0..];
    if (eqlCI(p, "border-inline-style")) return SH_BORDER_INLINE_STYLE[0..];
    if (eqlCI(p, "border-inline-color")) return SH_BORDER_INLINE_COLOR[0..];
    if (eqlCI(p, "border-block-start")) return SH_BORDER_BLOCK_START[0..];
    if (eqlCI(p, "border-block-end")) return SH_BORDER_BLOCK_END[0..];
    if (eqlCI(p, "border-inline-start")) return SH_BORDER_INLINE_START[0..];
    if (eqlCI(p, "border-inline-end")) return SH_BORDER_INLINE_END[0..];
    if (eqlCI(p, "border-block")) return SH_BORDER_BLOCK[0..];
    if (eqlCI(p, "border-inline")) return SH_BORDER_INLINE[0..];
    if (eqlCI(p, "outline")) return SH_OUTLINE[0..];
    if (eqlCI(p, "column-rule")) return SH_COLUMN_RULE[0..];
    if (eqlCI(p, "background")) return SH_BACKGROUND[0..];
    if (eqlCI(p, "font")) return SH_FONT[0..];
    if (eqlCI(p, "flex")) return SH_FLEX[0..];
    if (eqlCI(p, "flex-flow")) return SH_FLEX_FLOW[0..];
    if (eqlCI(p, "gap") || eqlCI(p, "grid-gap")) return SH_GAP[0..];
    if (eqlCI(p, "place-content")) return SH_PLACE_CONTENT[0..];
    if (eqlCI(p, "place-items")) return SH_PLACE_ITEMS[0..];
    if (eqlCI(p, "place-self")) return SH_PLACE_SELF[0..];
    if (eqlCI(p, "overflow")) return SH_OVERFLOW[0..];
    if (eqlCI(p, "overscroll-behavior")) return SH_OVERSCROLL_BEHAVIOR[0..];
    if (eqlCI(p, "grid-column")) return SH_GRID_COLUMN[0..];
    if (eqlCI(p, "grid-row")) return SH_GRID_ROW[0..];
    if (eqlCI(p, "grid-area")) return SH_GRID_AREA[0..];
    if (eqlCI(p, "grid-template")) return SH_GRID_TEMPLATE[0..];
    if (eqlCI(p, "grid")) return SH_GRID[0..];
    if (eqlCI(p, "text-decoration")) return SH_TEXT_DECORATION[0..];
    if (eqlCI(p, "list-style")) return SH_LIST_STYLE[0..];
    if (eqlCI(p, "columns")) return SH_COLUMNS[0..];
    if (eqlCI(p, "animation")) return SH_ANIMATION[0..];
    if (eqlCI(p, "transition")) return SH_TRANSITION[0..];
    if (eqlCI(p, "mask")) return SH_MASK[0..];
    if (eqlCI(p, "container")) return SH_CONTAINER[0..];
    return SH_EMPTY[0..];
}

/// Returns `true` if `prop` is a recognized CSS shorthand property (ASCII case-insensitive).
pub fn isCssShorthand(prop: []const u8): bool {
    return getCssShorthandLonghands(prop).len > 0;
}

// ============================================================================
// 3. Pure-Slice Lexical & Classification Helpers
// ============================================================================

fn isWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

fn toLowerByte(c: u8): u8 {
    return if (c >= 'A' && c <= 'Z') c + 32 else c;
}

fn trimWs(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isWs(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isWs(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn eqlCI(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerByte(a[i]) != toLowerByte(b[i])) return false;
    }
    return true;
}

fn startsWithCI(s: []const u8, pfx: []const u8): bool {
    if (s.len < pfx.len) return false;
    return eqlCI(s[0..pfx.len], pfx);
}

fn endsWithCI(s: []const u8, sfx: []const u8): bool {
    if (s.len < sfx.len) return false;
    return eqlCI(s[s.len - sfx.len ..], sfx);
}

fn containsCI(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (eqlCI(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn isCssWideKw(s: []const u8): bool {
    const t = trimWs(s);
    return eqlCI(t, "inherit") || eqlCI(t, "initial") || eqlCI(t, "unset") ||
        eqlCI(t, "revert") || eqlCI(t, "revert-layer");
}

fn canonicalWideKw(s: []const u8): []const u8 {
    const t = trimWs(s);
    if (eqlCI(t, "inherit")) return "inherit";
    if (eqlCI(t, "initial")) return "initial";
    if (eqlCI(t, "unset")) return "unset";
    if (eqlCI(t, "revert")) return "revert";
    return "revert-layer";
}

fn hasImportantMarker(s: []const u8): bool {
    let i: usize = 0;
    let q: u8 = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (q != 0) {
            if (ch == '\\' && i + 1 < s.len) { i += 1; continue; }
            if (ch == q) q = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { q = ch; continue; }
        if (ch == '!') {
            let j = i + 1;
            while (j < s.len && isWs(s[j])) : (j += 1) {}
            if (startsWithCI(s[j..], "important")) return true;
        }
    }
    return false;
}

fn hasVarFunc(s: []const u8): bool {
    let i: usize = 0;
    let q: u8 = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (q != 0) {
            if (ch == '\\' && i + 1 < s.len) { i += 1; continue; }
            if (ch == q) q = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { q = ch; continue; }
        if (startsWithCI(s[i..], "var(")) {
            if (i == 0 || isWs(s[i - 1]) || s[i - 1] == '(' || s[i - 1] == ',' || s[i - 1] == '/') return true;
        }
    }
    return false;
}

fn hasBalancedDelims(s: []const u8): bool {
    let paren: i32 = 0;
    let bracket: i32 = 0;
    let q: u8 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (q != 0) {
            if (ch == '\\' && i + 1 < s.len) { i += 1; continue; }
            if (ch == q) q = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { q = ch; continue; }
        if (ch == '(') paren += 1
        else if (ch == ')') { paren -= 1; if (paren < 0) return false; }
        else if (ch == '[') bracket += 1
        else if (ch == ']') { bracket -= 1; if (bracket < 0) return false; }
    }
    return q == 0 && paren == 0 && bracket == 0;
}

fn appendLower(out: *OwnedBytes, s: []const u8)! {
    out.reserve(s.len)?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out.appendByte(toLowerByte(s[i]))?;
    }
}

fn toLowerOwned(alloc: std.mem.Allocator, s: []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    appendLower(&out, s)?;
    return out;
}

/// Splits top-level whitespace-separated tokens while preserving `(...)`, `[...]`,
/// quoted strings, and separating bare `/` tokens outside parens/quotes.
fn splitCssTokens(alloc: std.mem.Allocator, s: []const u8, isolate_slash: bool): ManagedVec<[]const u8>! {
    let out = ManagedVec<[]const u8>.init(alloc);
    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len && isWs(s[i])) : (i += 1) {}
        if (i >= s.len) break;
        if (isolate_slash && s[i] == '/') {
            out.push(s[i .. i + 1])?;
            i += 1;
            continue;
        }
        const start = i;
        let paren: i32 = 0;
        let bracket: i32 = 0;
        let q: u8 = 0;
        while (i < s.len) : (i += 1) {
            const ch = s[i];
            if (q != 0) {
                if (ch == '\\' && i + 1 < s.len) { i += 1; continue; }
                if (ch == q) {
                    q = 0;
                    if (paren == 0 && bracket == 0 && start < i && s[start] == ch) {
                        i += 1;
                        break;
                    }
                }
                continue;
            }
            if (ch == '"' || ch == '\'') {
                if (paren == 0 && bracket == 0 && i > start) break;
                q = ch;
                continue;
            }
            if (ch == '(') { paren += 1; continue; }
            if (ch == ')') {
                if (paren > 0) paren -= 1;
                continue;
            }
            if (ch == '[') {
                if (paren == 0 && bracket == 0 && i > start) break;
                bracket += 1;
                continue;
            }
            if (ch == ']') {
                if (bracket > 0) bracket -= 1;
                if (paren == 0 && bracket == 0 && s[start] == '[') {
                    i += 1;
                    break;
                }
                continue;
            }
            if (paren == 0 && bracket == 0) {
                if (isWs(ch)) break;
                if (isolate_slash && ch == '/') break;
            }
        }
        if (i > start) {
            out.push(s[start..i])?;
        }
    }
    return out;
}

/// Splits `s` on top-level `delim` (outside parens, brackets, and quotes).
fn splitTopLevelDelim(alloc: std.mem.Allocator, s: []const u8, delim: u8): ManagedVec<[]const u8>! {
    let out = ManagedVec<[]const u8>.init(alloc);
    let paren: i32 = 0;
    let bracket: i32 = 0;
    let q: u8 = 0;
    let seg_start: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (q != 0) {
            if (ch == '\\' && i + 1 < s.len) { i += 1; continue; }
            if (ch == q) q = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { q = ch; continue; }
        if (ch == '(') paren += 1
        else if (ch == ')') { if (paren > 0) paren -= 1; }
        else if (ch == '[') bracket += 1
        else if (ch == ']') { if (bracket > 0) bracket -= 1; }
        else if (ch == delim && paren == 0 && bracket == 0) {
            out.push(trimWs(s[seg_start..i]))?;
            seg_start = i + 1;
        }
    }
    out.push(trimWs(s[seg_start..]))?;
    return out;
}

fn isMathFuncTok(tok: []const u8): bool {
    return (startsWithCI(tok, "calc(") || startsWithCI(tok, "min(") ||
        startsWithCI(tok, "max(") || startsWithCI(tok, "clamp(")) &&
        tok.len >= 6 && tok[tok.len - 1] == ')';
}

fn isZeroNumberStr(tok: []const u8): bool {
    if (tok.len == 0) return false;
    let i: usize = 0;
    if (tok[i] == '+' || tok[i] == '-') i += 1;
    if (i >= tok.len) return false;
    let seen_digit = false;
    let seen_dot = false;
    while (i < tok.len) : (i += 1) {
        const ch = tok[i];
        if (ch == '.') {
            if (seen_dot) return false;
            seen_dot = true;
        } else if (ch == '0') {
            seen_digit = true;
        } else {
            return false;
        }
    }
    return seen_digit;
}

fn normZeroPx(tok: []const u8): []const u8 {
    return if (isZeroNumberStr(tok)) "0px" else tok;
}

fn parseNumberPrefixEnd(s: []const u8): usize? {
    if (s.len == 0) return null;
    let i: usize = 0;
    if (s[i] == '+' || s[i] == '-') i += 1;
    let seen_digit = false;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) seen_digit = true;
    if (i < s.len && s[i] == '.') {
        i += 1;
        while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) seen_digit = true;
    }
    if (!seen_digit) return null;
    if (i < s.len && (s[i] == 'e' || s[i] == 'E')) {
        let j = i + 1;
        if (j < s.len && (s[j] == '+' || s[j] == '-')) j += 1;
        let exp_digits = false;
        while (j < s.len && s[j] >= '0' && s[j] <= '9') : (j += 1) exp_digits = true;
        if (exp_digits) i = j;
    }
    return i;
}

fn isPureNumber(tok: []const u8): bool {
    const end = parseNumberPrefixEnd(tok) ?? return false;
    return end == tok.len;
}

fn isNonNegNumber(tok: []const u8): bool {
    if (!isPureNumber(tok)) return false;
    const v = std.fmt.parseFloat(f64, tok) catch return false;
    return v >= 0.0;
}

fn isLengthUnit(u: []const u8): bool {
    return eqlCI(u, "px") || eqlCI(u, "em") || eqlCI(u, "rem") || eqlCI(u, "ex") ||
        eqlCI(u, "ch") || eqlCI(u, "vw") || eqlCI(u, "vh") || eqlCI(u, "vmin") ||
        eqlCI(u, "vmax") || eqlCI(u, "vi") || eqlCI(u, "vb") || eqlCI(u, "svw") ||
        eqlCI(u, "svh") || eqlCI(u, "lvw") || eqlCI(u, "lvh") || eqlCI(u, "dvw") ||
        eqlCI(u, "dvh") || eqlCI(u, "cm") || eqlCI(u, "mm") || eqlCI(u, "in") ||
        eqlCI(u, "pt") || eqlCI(u, "pc") || eqlCI(u, "q") || eqlCI(u, "lh") ||
        eqlCI(u, "rlh") || eqlCI(u, "cqw") || eqlCI(u, "cqh") || eqlCI(u, "cqi") ||
        eqlCI(u, "cqb") || eqlCI(u, "cqmin") || eqlCI(u, "cqmax");
}

fn isLengthOrPct(tok: []const u8, allow_neg: bool): bool {
    if (isMathFuncTok(tok)) return true;
    const end = parseNumberPrefixEnd(tok) ?? return false;
    const num = std.fmt.parseFloat(f64, tok[0..end]) catch return false;
    if (!allow_neg && num < 0.0) return false;
    const unit = tok[end..];
    if (unit.len == 0) return num == 0.0;
    return std.mem.eql(u8, unit, "%") || isLengthUnit(unit);
}

fn isTimeTok(tok: []const u8): bool {
    if (isMathFuncTok(tok)) return false;
    const end = parseNumberPrefixEnd(tok) ?? return false;
    const unit = tok[end..];
    return eqlCI(unit, "s") || eqlCI(unit, "ms");
}

fn isBorderStyleKw(tok: []const u8): bool {
    return eqlCI(tok, "none") || eqlCI(tok, "hidden") || eqlCI(tok, "dotted") ||
        eqlCI(tok, "dashed") || eqlCI(tok, "solid") || eqlCI(tok, "double") ||
        eqlCI(tok, "groove") || eqlCI(tok, "ridge") || eqlCI(tok, "inset") || eqlCI(tok, "outset");
}

fn isBorderWidthTok(tok: []const u8): bool {
    if (eqlCI(tok, "thin") || eqlCI(tok, "medium") || eqlCI(tok, "thick")) return true;
    return isLengthOrPct(tok, false);
}

fn isTimingFnTok(tok: []const u8): bool {
    return eqlCI(tok, "ease") || eqlCI(tok, "linear") || eqlCI(tok, "ease-in") ||
        eqlCI(tok, "ease-out") || eqlCI(tok, "ease-in-out") || eqlCI(tok, "step-start") ||
        eqlCI(tok, "step-end") || startsWithCI(tok, "cubic-bezier(") ||
        startsWithCI(tok, "steps(") || startsWithCI(tok, "linear(");
}

fn isImageTok(tok: []const u8): bool {
    return startsWithCI(tok, "url(") || startsWithCI(tok, "linear-gradient(") ||
        startsWithCI(tok, "radial-gradient(") || startsWithCI(tok, "conic-gradient(") ||
        startsWithCI(tok, "repeating-linear-gradient(") || startsWithCI(tok, "repeating-radial-gradient(") ||
        startsWithCI(tok, "repeating-conic-gradient(") || startsWithCI(tok, "image-set(") ||
        startsWithCI(tok, "cross-fade(") || startsWithCI(tok, "image(");
}

fn isOverflowKw(tok: []const u8): bool {
    return eqlCI(tok, "visible") || eqlCI(tok, "hidden") || eqlCI(tok, "clip") ||
        eqlCI(tok, "scroll") || eqlCI(tok, "auto");
}

fn isOverscrollKw(tok: []const u8): bool {
    return eqlCI(tok, "auto") || eqlCI(tok, "contain") || eqlCI(tok, "none");
}

fn isFlexDirKw(tok: []const u8): bool {
    return eqlCI(tok, "row") || eqlCI(tok, "row-reverse") || eqlCI(tok, "column") || eqlCI(tok, "column-reverse");
}

fn isFlexWrapKw(tok: []const u8): bool {
    return eqlCI(tok, "nowrap") || eqlCI(tok, "wrap") || eqlCI(tok, "wrap-reverse");
}

fn isBgRepeatKw(tok: []const u8): bool {
    return eqlCI(tok, "repeat-x") || eqlCI(tok, "repeat-y") || eqlCI(tok, "repeat") ||
        eqlCI(tok, "space") || eqlCI(tok, "round") || eqlCI(tok, "no-repeat");
}

fn isBgAttachKw(tok: []const u8): bool {
    return eqlCI(tok, "scroll") || eqlCI(tok, "fixed") || eqlCI(tok, "local");
}

fn isBoxKw(tok: []const u8): bool {
    return eqlCI(tok, "border-box") || eqlCI(tok, "padding-box") || eqlCI(tok, "content-box");
}

fn isMaskBoxKw(tok: []const u8): bool {
    return isBoxKw(tok) || eqlCI(tok, "fill-box") || eqlCI(tok, "stroke-box") || eqlCI(tok, "view-box");
}

fn isPosKw(tok: []const u8): bool {
    return eqlCI(tok, "left") || eqlCI(tok, "right") || eqlCI(tok, "top") ||
        eqlCI(tok, "bottom") || eqlCI(tok, "center");
}

fn isFontStretchKw(tok: []const u8): bool {
    return eqlCI(tok, "ultra-condensed") || eqlCI(tok, "extra-condensed") || eqlCI(tok, "condensed") ||
        eqlCI(tok, "semi-condensed") || eqlCI(tok, "semi-expanded") || eqlCI(tok, "expanded") ||
        eqlCI(tok, "extra-expanded") || eqlCI(tok, "ultra-expanded");
}

fn isSystemFontKw(tok: []const u8): bool {
    return eqlCI(tok, "caption") || eqlCI(tok, "icon") || eqlCI(tok, "menu") ||
        eqlCI(tok, "message-box") || eqlCI(tok, "small-caption") || eqlCI(tok, "status-bar");
}

fn isFontSizeKw(tok: []const u8): bool {
    return eqlCI(tok, "xx-small") || eqlCI(tok, "x-small") || eqlCI(tok, "small") ||
        eqlCI(tok, "medium") || eqlCI(tok, "large") || eqlCI(tok, "x-large") ||
        eqlCI(tok, "xx-large") || eqlCI(tok, "xxx-large") || eqlCI(tok, "smaller") || eqlCI(tok, "larger");
}

fn isValidCssIdentStr(tok: []const u8): bool {
    if (tok.len == 0) return false;
    let i: usize = 0;
    if (tok[i] == '-') i += 1;
    if (i >= tok.len) return false;
    const c0 = tok[i];
    if (!((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '_' || c0 == '-' || c0 >= 0x80)) {
        return false;
    }
    while (i < tok.len) : (i += 1) {
        const ch = tok[i];
        const ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch >= 0x80;
        if (!ok) return false;
    }
    return true;
}

fn isPureGridIdent(s: []const u8): bool {
    const t = trimWs(s);
    if (t.len == 0) return false;
    if (eqlCI(t, "auto") || eqlCI(t, "span")) return false;
    return isValidCssIdentStr(t);
}

fn isValidGridLineSegment(alloc: std.mem.Allocator, seg: []const u8): bool! {
    const t = trimWs(seg);
    if (t.len == 0) return false;
    let toks = splitCssTokens(alloc, t, false)?;
    if (toks.len == 0 || toks.len > 3) return false;
    if (toks.len == 1) {
        if (eqlCI(toks.items[0], "auto")) return true;
        if (eqlCI(toks.items[0], "span")) return false;
        if (iv := std.fmt.parseInt(i64, toks.items[0], 10) catch null) {
            return iv != 0;
        }
        return isValidCssIdentStr(toks.items[0]);
    }
    let has_span = false;
    let has_int = false;
    let has_ident = false;
    let i: usize = 0;
    while (i < toks.len) : (i += 1) {
        const tk = toks.items[i];
        if (eqlCI(tk, "span")) {
            if (has_span) return false;
            has_span = true;
        } else if (iv := std.fmt.parseInt(i64, tk, 10) catch null) {
            if (has_int || iv == 0) return false;
            has_int = true;
        } else if (eqlCI(tk, "auto")) {
            return false;
        } else if (isValidCssIdentStr(tk)) {
            if (has_ident) return false;
            has_ident = true;
        } else {
            return false;
        }
    }
    if (has_span && !has_int && !has_ident) return false;
    if (has_span && has_int) {
        // span integer must be positive
        let k: usize = 0;
        while (k < toks.len) : (k += 1) {
            if (iv := std.fmt.parseInt(i64, toks.items[k], 10) catch null) {
                if (iv <= 0) return false;
            }
        }
    }
    return true;
}

fn normalizeGridLineSegment(alloc: std.mem.Allocator, seg: []const u8): OwnedBytes! {
    let toks = splitCssTokens(alloc, trimWs(seg), false)?;
    let out = OwnedBytes.init(alloc);
    if (toks.len == 1) {
        if (eqlCI(toks.items[0], "auto")) {
            out.appendSlice("auto")?;
        } else {
            out.appendSlice(toks.items[0])?;
        }
        return out;
    }
    // Canonical order: [span] [<integer>] [<custom-ident>]
    let has_span = false;
    let int_tok: []const u8 = "";
    let ident_tok: []const u8 = "";
    let i: usize = 0;
    while (i < toks.len) : (i += 1) {
        const tk = toks.items[i];
        if (eqlCI(tk, "span")) has_span = true
        else if ((std.fmt.parseInt(i64, tk, 10) catch null) != null) int_tok = tk
        else ident_tok = tk;
    }
    if (has_span) {
        out.appendSlice("span")?;
        if (int_tok.len > 0 && !(ident_tok.len > 0 && std.mem.eql(u8, int_tok, "1"))) {
            out.appendByte(' ')?;
            out.appendSlice(int_tok)?;
        }
        if (ident_tok.len > 0) {
            out.appendByte(' ')?;
            out.appendSlice(ident_tok)?;
        }
    } else {
        if (int_tok.len > 0) out.appendSlice(int_tok)?;
        if (ident_tok.len > 0) {
            if (out.len > 0) out.appendByte(' ')?;
            out.appendSlice(ident_tok)?;
        }
    }
    return out;
}

fn appendCollapsed4(out: *OwnedBytes, vals: [4][]const u8)! {
    const t = vals[0];
    const r = vals[1];
    const b = vals[2];
    const l = vals[3];
    if (std.mem.eql(u8, t, r) && std.mem.eql(u8, t, b) && std.mem.eql(u8, t, l)) {
        out.appendSlice(t)?;
    } else if (std.mem.eql(u8, t, b) && std.mem.eql(u8, r, l)) {
        out.appendSlice(t)?;
        out.appendByte(' ')?;
        out.appendSlice(r)?;
    } else if (std.mem.eql(u8, r, l)) {
        out.appendSlice(t)?;
        out.appendByte(' ')?;
        out.appendSlice(r)?;
        out.appendByte(' ')?;
        out.appendSlice(b)?;
    } else {
        out.appendSlice(t)?;
        out.appendByte(' ')?;
        out.appendSlice(r)?;
        out.appendByte(' ')?;
        out.appendSlice(b)?;
        out.appendByte(' ')?;
        out.appendSlice(l)?;
    }
}

fn expand4EdgeSlices(toks: []const []const u8): ([4][]const u8)? {
    if (toks.len < 1 || toks.len > 4) return null;
    const t = toks[0];
    const r = if (toks.len >= 2) toks[1] else t;
    const b = if (toks.len >= 3) toks[2] else t;
    const l = if (toks.len >= 4) toks[3] else r;
    const res: [4][]const u8 = [ t, r, b, l ];
    return res;
}

fn joinOwnedParts(alloc: std.mem.Allocator, parts: []const []const u8, sep: []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        if (i > 0) out.appendSlice(sep)?;
        out.appendSlice(parts[i])?;
    }
    return out;
}

// ============================================================================
// 4. Shorthand Expansion Helpers
// ============================================================================

struct BorderTriple {
    width: OwnedBytes,
    style: OwnedBytes,
    color: OwnedBytes,

    pub fn deinit(*_) { _.~init(); }
    ~init() {
        _.width.deinit();
        _.style.deinit();
        _.color.deinit();
    }
}

fn parseBorderTriple(alloc: std.mem.Allocator, val: []const u8, is_outline: bool): BorderTriple?! {
    let toks = splitCssTokens(alloc, val, false)?;
    if (toks.len == 0 || toks.len > 3) return null;
    let has_w = false;
    let has_s = false;
    let has_c = false;
    let w = OwnedBytes.fromSlice(alloc, "medium")?;
    let st = OwnedBytes.fromSlice(alloc, "none")?;
    let col = OwnedBytes.fromSlice(alloc, if (is_outline) "currentcolor" else "currentcolor")?;

    let i: usize = 0;
    while (i < toks.len) : (i += 1) {
        const tk = toks.items[i];
        if (isBorderStyleKw(tk) || (is_outline && eqlCI(tk, "auto"))) {
            if (has_s) return null;
            has_s = true;
            st.clear();
            appendLower(&st, tk)?;
        } else if (isBorderWidthTok(tk)) {
            if (has_w) return null;
            has_w = true;
            w.clear();
            if (isZeroNumberStr(tk)) {
                w.appendSlice("0px")?;
            } else {
                appendLower(&w, tk)?;
            }
        } else {
            if (has_c) return null;
            has_c = true;
            col.clear();
            col.appendSlice(tk)?;
        }
    }
    return BorderTriple{
        width: move w,
        style: move st,
        color: move col,
    };
}

fn expandBorderRadius(alloc: std.mem.Allocator, val: []const u8, out_pairs: *CssLonghandList): bool! {
    let sides = splitTopLevelDelim(alloc, val, '/')?;
    if (sides.len == 0 || sides.len > 2) return false;
    if (sides.items[0].len == 0) return false;
    if (sides.len == 2 && sides.items[1].len == 0) return false;

    let h_toks = splitCssTokens(alloc, sides.items[0], false)?;
    if (h_toks.len < 1 || h_toks.len > 4) return false;
    let i: usize = 0;
    while (i < h_toks.len) : (i += 1) {
        if (!isLengthOrPct(h_toks.items[i], false)) return false;
    }
    const h = expand4EdgeSlices(h_toks.items) ?? return false;

    let v_toks = if (sides.len == 2) splitCssTokens(alloc, sides.items[1], false)? else ManagedVec<[]const u8>.init(alloc);
    let v = h;
    if (sides.len == 2) {
        if (v_toks.len < 1 || v_toks.len > 4) return false;
        let k: usize = 0;
        while (k < v_toks.len) : (k += 1) {
            if (!isLengthOrPct(v_toks.items[k], false)) return false;
        }
        v = expand4EdgeSlices(v_toks.items) ?? return false;
    }

    let idx: usize = 0;
    while (idx < 4) : (idx += 1) {
        const hn = normZeroPx(h[idx]);
        const vn = normZeroPx(v[idx]);
        if (std.mem.eql(u8, hn, vn)) {
            out_pairs.pushPair(SH_BORDER_RADIUS[idx], hn)?;
        } else {
            let combined = OwnedBytes.init(alloc);
            combined.appendSlice(hn)?;
            combined.appendByte(' ')?;
            combined.appendSlice(vn)?;
            out_pairs.pushPair(SH_BORDER_RADIUS[idx], combined.asSlice())?;
        }
    }
    return true;
}

fn expandFlex(alloc: std.mem.Allocator, val: []const u8, out_pairs: *CssLonghandList): bool! {
    let toks = splitCssTokens(alloc, val, false)?;
    if (toks.len == 0 || toks.len > 3) return false;
    if (toks.len == 1) {
        const t0 = toks.items[0];
        if (eqlCI(t0, "none")) {
            out_pairs.pushPair("flex-grow", "0")?;
            out_pairs.pushPair("flex-shrink", "0")?;
            out_pairs.pushPair("flex-basis", "auto")?;
            return true;
        }
        if (eqlCI(t0, "auto")) {
            out_pairs.pushPair("flex-grow", "1")?;
            out_pairs.pushPair("flex-shrink", "1")?;
            out_pairs.pushPair("flex-basis", "auto")?;
            return true;
        }
    }
    let nums: [2][]const u8 = [ "", "" ];
    let num_cnt: usize = 0;
    let basis: []const u8 = "";
    let has_basis = false;
    let seen_num_after_basis = false;

    let i: usize = 0;
    while (i < toks.len) : (i += 1) {
        const tk = toks.items[i];
        if (isNonNegNumber(tk)) {
            if (isZeroNumberStr(tk) && num_cnt == 2 && !has_basis) {
                basis = "0px";
                has_basis = true;
            } else if (num_cnt < 2 && (!has_basis || !seen_num_after_basis)) {
                nums[num_cnt] = tk;
                num_cnt += 1;
                if (has_basis) seen_num_after_basis = true;
            } else {
                return false;
            }
        } else if (isPureNumber(tk)) {
            // Negative unitless flex-grow / flex-shrink is invalid
            return false;
        } else {
            if (has_basis) return false;
            if (!isLengthOrPct(tk, false) && !eqlCI(tk, "auto") && !eqlCI(tk, "content") &&
                !eqlCI(tk, "min-content") && !eqlCI(tk, "max-content") && !eqlCI(tk, "fit-content")) {
                return false;
            }
            basis = normZeroPx(tk);
            has_basis = true;
        }
    }
    if (num_cnt == 0 && !has_basis) return false;
    const grow = if (num_cnt >= 1) nums[0] else "1";
    const shrink = if (num_cnt >= 2) nums[1] else "1";
    const final_basis = if (has_basis) basis else "0%";
    out_pairs.pushPair("flex-grow", grow)?;
    out_pairs.pushPair("flex-shrink", shrink)?;
    out_pairs.pushPair("flex-basis", final_basis)?;
    return true;
}

fn expandPlace(alloc: std.mem.Allocator, prop: []const u8, val: []const u8, out_pairs: *CssLonghandList): bool! {
    let toks = splitCssTokens(alloc, val, false)?;
    if (toks.len == 0 || toks.len > 4) return false;
    let a_prop: []const u8 = "align-content";
    let j_prop: []const u8 = "justify-content";
    let is_content = true;
    if (eqlCI(prop, "place-items")) {
        a_prop = "align-items";
        j_prop = "justify-items";
        is_content = false;
    } else if (eqlCI(prop, "place-self")) {
        a_prop = "align-self";
        j_prop = "justify-self";
        is_content = false;
    }

    const first_is_mod = eqlCI(toks.items[0], "first") || eqlCI(toks.items[0], "last") ||
        eqlCI(toks.items[0], "safe") || eqlCI(toks.items[0], "unsafe") || eqlCI(toks.items[0], "legacy");
    const split_at: usize = if (first_is_mod) 2 else 1;
    if (split_at > toks.len) return false;

    let a_val = OwnedBytes.init(alloc);
    if (split_at == 2 && eqlCI(toks.items[0], "first") && eqlCI(toks.items[1], "baseline")) {
        a_val.appendSlice("baseline")?;
    } else {
        let k: usize = 0;
        while (k < split_at) : (k += 1) {
            if (k > 0) a_val.appendByte(' ')?;
            appendLower(&a_val, toks.items[k])?;
        }
    }

    let j_val = OwnedBytes.init(alloc);
    if (split_at == toks.len) {
        if (is_content && (std.mem.eql(u8, a_val.asSlice(), "baseline") || std.mem.eql(u8, a_val.asSlice(), "last baseline"))) {
            j_val.appendSlice("start")?;
        } else {
            j_val.appendSlice(a_val.asSlice())?;
        }
    } else {
        const rem = toks.items[split_at..];
        if (rem.len > 2) return false;
        if (rem.len == 2 && eqlCI(rem[0], "first") && eqlCI(rem[1], "baseline")) {
            j_val.appendSlice("baseline")?;
        } else {
            let k: usize = 0;
            while (k < rem.len) : (k += 1) {
                if (k > 0) j_val.appendByte(' ')?;
                appendLower(&j_val, rem[k])?;
            }
        }
    }

    out_pairs.pushPair(a_prop, a_val.asSlice())?;
    out_pairs.pushPair(j_prop, j_val.asSlice())?;
    return true;
}

fn expandFont(alloc: std.mem.Allocator, val: []const u8, out_pairs: *CssLonghandList): bool! {
    const trimmed = trimWs(val);
    if (isSystemFontKw(trimmed)) {
        let low = toLowerOwned(alloc, trimmed)?;
        out_pairs.pushPair("font-style", "normal")?;
        out_pairs.pushPair("font-variant-caps", "normal")?;
        out_pairs.pushPair("font-weight", "normal")?;
        out_pairs.pushPair("font-stretch", "normal")?;
        out_pairs.pushPair("font-size", "")?;
        out_pairs.pushPair("line-height", "normal")?;
        out_pairs.pushPair("font-family", low.asSlice())?;
        out_pairs.pushPair("font-variant-ligatures", "normal")?;
        out_pairs.pushPair("font-variant-alternates", "normal")?;
        out_pairs.pushPair("font-variant-numeric", "normal")?;
        out_pairs.pushPair("font-variant-east-asian", "normal")?;
        out_pairs.pushPair("font-variant-position", "normal")?;
        out_pairs.pushPair("font-variant-emoji", "normal")?;
        return true;
    }

    let toks = splitCssTokens(alloc, trimmed, true)?;
    if (toks.len < 2) return false;

    let f_style = OwnedBytes.fromSlice(alloc, "normal")?;
    let f_var = OwnedBytes.fromSlice(alloc, "normal")?;
    let f_weight = OwnedBytes.fromSlice(alloc, "normal")?;
    let f_stretch = OwnedBytes.fromSlice(alloc, "normal")?;
    let seen_style = false;
    let seen_var = false;
    let seen_weight = false;
    let seen_stretch = false;
    let normal_count: usize = 0;

    let i: usize = 0;
    while (i < toks.len) {
        const tk = toks.items[i];
        if (eqlCI(tk, "normal")) {
            normal_count += 1;
            if (normal_count > 4) return false;
            i += 1;
            continue;
        }
        if (eqlCI(tk, "italic") || eqlCI(tk, "oblique")) {
            if (seen_style) return false;
            seen_style = true;
            f_style.clear();
            appendLower(&f_style, tk)?;
            i += 1;
            if (eqlCI(tk, "oblique") && i < toks.len && (endsWithCI(toks.items[i], "deg") || endsWithCI(toks.items[i], "rad") || endsWithCI(toks.items[i], "grad") || endsWithCI(toks.items[i], "turn"))) {
                f_style.appendByte(' ')?;
                appendLower(&f_style, toks.items[i])?;
                i += 1;
            }
            continue;
        }
        if (eqlCI(tk, "small-caps")) {
            if (seen_var) return false;
            seen_var = true;
            f_var.clear();
            f_var.appendSlice("small-caps")?;
            i += 1;
            continue;
        }
        if (eqlCI(tk, "bold") || eqlCI(tk, "bolder") || eqlCI(tk, "lighter") || isNonNegNumber(tk)) {
            if (seen_weight) return false;
            seen_weight = true;
            f_weight.clear();
            appendLower(&f_weight, tk)?;
            i += 1;
            continue;
        }
        if (isFontStretchKw(tk)) {
            if (seen_stretch) return false;
            seen_stretch = true;
            f_stretch.clear();
            appendLower(&f_stretch, tk)?;
            i += 1;
            continue;
        }
        break;
    }

    if (i >= toks.len) return false;
    const sz_tok = toks.items[i];
    if (!isLengthOrPct(sz_tok, false) && !isFontSizeKw(sz_tok)) return false;
    let f_size = OwnedBytes.init(alloc);
    f_size.appendSlice(normZeroPx(sz_tok))?;
    i += 1;

    let f_lh = OwnedBytes.fromSlice(alloc, "normal")?;
    if (i < toks.len && std.mem.eql(u8, toks.items[i], "/")) {
        i += 1;
        if (i >= toks.len) return false;
        const lh_tok = toks.items[i];
        if (!eqlCI(lh_tok, "normal") && !isNonNegNumber(lh_tok) && !isLengthOrPct(lh_tok, false)) {
            return false;
        }
        f_lh.clear();
        if (eqlCI(lh_tok, "normal")) {
            f_lh.appendSlice("normal")?;
        } else {
            f_lh.appendSlice(lh_tok)?;
        }
        i += 1;
    }

    if (i >= toks.len) return false;
    // Remaining tokens form font-family
    let fam = OwnedBytes.init(alloc);
    let k = i;
    while (k < toks.len) : (k += 1) {
        if (k > i) fam.appendByte(' ')?;
        fam.appendSlice(toks.items[k])?;
    }

    out_pairs.pushPair("font-style", f_style.asSlice())?;
    out_pairs.pushPair("font-variant-caps", f_var.asSlice())?;
    out_pairs.pushPair("font-weight", f_weight.asSlice())?;
    out_pairs.pushPair("font-stretch", f_stretch.asSlice())?;
    out_pairs.pushPair("font-size", f_size.asSlice())?;
    out_pairs.pushPair("line-height", f_lh.asSlice())?;
    out_pairs.pushPair("font-family", fam.asSlice())?;
    out_pairs.pushPair("font-variant-ligatures", "normal")?;
    out_pairs.pushPair("font-variant-alternates", "normal")?;
    out_pairs.pushPair("font-variant-numeric", "normal")?;
    out_pairs.pushPair("font-variant-east-asian", "normal")?;
    out_pairs.pushPair("font-variant-position", "normal")?;
    out_pairs.pushPair("font-variant-emoji", "normal")?;
    return true;
}

fn expandBackground(alloc: std.mem.Allocator, val: []const u8, out_pairs: *CssLonghandList): bool! {
    let layers = splitTopLevelDelim(alloc, val, ',')?;
    if (layers.len == 0) return false;

    let imgs = OwnedBytes.init(alloc);
    let poss = OwnedBytes.init(alloc);
    let sizes = OwnedBytes.init(alloc);
    let reps = OwnedBytes.init(alloc);
    let atts = OwnedBytes.init(alloc);
    let origs = OwnedBytes.init(alloc);
    let clips = OwnedBytes.init(alloc);
    let bg_color = OwnedBytes.fromSlice(alloc, "transparent")?;

    let li: usize = 0;
    while (li < layers.len) : (li += 1) {
        const layer_s = layers.items[li];
        if (layer_s.len == 0) return false;
        const is_last = (li + 1 == layers.len);
        let toks = splitCssTokens(alloc, layer_s, true)?;
        if (toks.len == 0) return false;

        let img = OwnedBytes.fromSlice(alloc, "none")?;
        let pos_buf = OwnedBytes.init(alloc);
        let size_buf = OwnedBytes.init(alloc);
        let rep_buf = OwnedBytes.init(alloc);
        let att = OwnedBytes.fromSlice(alloc, "scroll")?;
        let box0 = OwnedBytes.init(alloc);
        let box1 = OwnedBytes.init(alloc);
        let box_cnt: usize = 0;
        let has_img = false;
        let has_att = false;
        let has_color = false;
        let has_slash = false;
        let rep_cnt: usize = 0;

        let ti: usize = 0;
        while (ti < toks.len) : (ti += 1) {
            const tk = toks.items[ti];
            if (std.mem.eql(u8, tk, "/")) {
                if (has_slash || pos_buf.len == 0) return false;
                has_slash = true;
                // Consume 1 or 2 size tokens
                let sz_cnt: usize = 0;
                while (ti + 1 < toks.len && sz_cnt < 2) {
                    const nxt = toks.items[ti + 1];
                    if (eqlCI(nxt, "cover") || eqlCI(nxt, "contain")) {
                        if (sz_cnt > 0) break;
                        size_buf.clear();
                        appendLower(&size_buf, nxt)?;
                        ti += 1;
                        sz_cnt = 2;
                        break;
                    } else if (eqlCI(nxt, "auto") || isLengthOrPct(nxt, false)) {
                        if (sz_cnt > 0) size_buf.appendByte(' ')?;
                        size_buf.appendSlice(normZeroPx(nxt))?;
                        ti += 1;
                        sz_cnt += 1;
                    } else {
                        break;
                    }
                }
                if (sz_cnt == 0) return false;
            } else if (eqlCI(tk, "none") || isImageTok(tk)) {
                if (has_img) return false;
                has_img = true;
                img.clear();
                img.appendSlice(if (eqlCI(tk, "none")) "none" else tk)?;
            } else if (isBgRepeatKw(tk)) {
                if (rep_cnt >= 2) return false;
                if (rep_cnt > 0) rep_buf.appendByte(' ')?;
                appendLower(&rep_buf, tk)?;
                rep_cnt += 1;
            } else if (isBgAttachKw(tk)) {
                if (has_att) return false;
                has_att = true;
                att.clear();
                appendLower(&att, tk)?;
            } else if (isBoxKw(tk) || eqlCI(tk, "text")) {
                if (box_cnt >= 2) return false;
                if (box_cnt == 0) {
                    appendLower(&box0, tk)?;
                } else {
                    appendLower(&box1, tk)?;
                }
                box_cnt += 1;
            } else if (isPosKw(tk) || isLengthOrPct(tk, true)) {
                if (pos_buf.len > 0) pos_buf.appendByte(' ')?;
                pos_buf.appendSlice(normZeroPx(tk))?;
            } else {
                if (!is_last || has_color) return false;
                has_color = true;
                bg_color.clear();
                bg_color.appendSlice(tk)?;
            }
        }

        if (li > 0) {
            imgs.appendSlice(", ")?;
            poss.appendSlice(", ")?;
            sizes.appendSlice(", ")?;
            reps.appendSlice(", ")?;
            atts.appendSlice(", ")?;
            origs.appendSlice(", ")?;
            clips.appendSlice(", ")?;
        }
        imgs.appendSlice(img.asSlice())?;
        poss.appendSlice(if (pos_buf.len > 0) pos_buf.asSlice() else "0% 0%")?;
        sizes.appendSlice(if (size_buf.len > 0) size_buf.asSlice() else "auto")?;
        reps.appendSlice(if (rep_buf.len > 0) rep_buf.asSlice() else "repeat")?;
        atts.appendSlice(att.asSlice())?;
        if (box_cnt == 0) {
            origs.appendSlice("padding-box")?;
            clips.appendSlice("border-box")?;
        } else if (box_cnt == 1) {
            if (std.mem.eql(u8, box0.asSlice(), "text")) {
                origs.appendSlice("padding-box")?;
                clips.appendSlice("text")?;
            } else {
                origs.appendSlice(box0.asSlice())?;
                clips.appendSlice(box0.asSlice())?;
            }
        } else {
            origs.appendSlice(box0.asSlice())?;
            clips.appendSlice(box1.asSlice())?;
        }
    }

    out_pairs.pushPair("background-image", imgs.asSlice())?;
    out_pairs.pushPair("background-position", poss.asSlice())?;
    out_pairs.pushPair("background-size", sizes.asSlice())?;
    out_pairs.pushPair("background-repeat", reps.asSlice())?;
    out_pairs.pushPair("background-attachment", atts.asSlice())?;
    out_pairs.pushPair("background-origin", origs.asSlice())?;
    out_pairs.pushPair("background-clip", clips.asSlice())?;
    out_pairs.pushPair("background-color", bg_color.asSlice())?;
    return true;
}

fn expandMask(alloc: std.mem.Allocator, val: []const u8, out_pairs: *CssLonghandList): bool! {
    let layers = splitTopLevelDelim(alloc, val, ',')?;
    if (layers.len == 0) return false;

    let imgs = OwnedBytes.init(alloc);
    let poss = OwnedBytes.init(alloc);
    let sizes = OwnedBytes.init(alloc);
    let reps = OwnedBytes.init(alloc);
    let origs = OwnedBytes.init(alloc);
    let clips = OwnedBytes.init(alloc);
    let comps = OwnedBytes.init(alloc);
    let modes = OwnedBytes.init(alloc);

    let li: usize = 0;
    while (li < layers.len) : (li += 1) {
        const layer_s = layers.items[li];
        if (layer_s.len == 0) return false;
        let toks = splitCssTokens(alloc, layer_s, true)?;
        if (toks.len == 0) return false;

        let img = OwnedBytes.fromSlice(alloc, "none")?;
        let pos_buf = OwnedBytes.init(alloc);
        let size_buf = OwnedBytes.init(alloc);
        let rep_buf = OwnedBytes.init(alloc);
        let box0 = OwnedBytes.init(alloc);
        let box1 = OwnedBytes.init(alloc);
        let comp = OwnedBytes.fromSlice(alloc, "add")?;
        let mode = OwnedBytes.fromSlice(alloc, "match-source")?;
        let box_cnt: usize = 0;
        let rep_cnt: usize = 0;
        let has_img = false;
        let has_slash = false;

        let ti: usize = 0;
        while (ti < toks.len) : (ti += 1) {
            const tk = toks.items[ti];
            if (std.mem.eql(u8, tk, "/")) {
                if (has_slash || pos_buf.len == 0) return false;
                has_slash = true;
                let sz_cnt: usize = 0;
                while (ti + 1 < toks.len && sz_cnt < 2) {
                    const nxt = toks.items[ti + 1];
                    if (eqlCI(nxt, "cover") || eqlCI(nxt, "contain")) {
                        if (sz_cnt > 0) break;
                        size_buf.clear();
                        appendLower(&size_buf, nxt)?;
                        ti += 1;
                        sz_cnt = 2;
                        break;
                    } else if (eqlCI(nxt, "auto") || isLengthOrPct(nxt, false)) {
                        if (sz_cnt > 0) size_buf.appendByte(' ')?;
                        size_buf.appendSlice(normZeroPx(nxt))?;
                        ti += 1;
                        sz_cnt += 1;
                    } else {
                        break;
                    }
                }
                if (sz_cnt == 0) return false;
            } else if (eqlCI(tk, "none") || isImageTok(tk)) {
                if (has_img) return false;
                has_img = true;
                img.clear();
                img.appendSlice(if (eqlCI(tk, "none")) "none" else tk)?;
            } else if (isBgRepeatKw(tk)) {
                if (rep_cnt >= 2) return false;
                if (rep_cnt > 0) rep_buf.appendByte(' ')?;
                appendLower(&rep_buf, tk)?;
                rep_cnt += 1;
            } else if (eqlCI(tk, "add") || eqlCI(tk, "subtract") || eqlCI(tk, "intersect") || eqlCI(tk, "exclude")) {
                comp.clear();
                appendLower(&comp, tk)?;
            } else if (eqlCI(tk, "alpha") || eqlCI(tk, "luminance") || eqlCI(tk, "match-source")) {
                mode.clear();
                appendLower(&mode, tk)?;
            } else if (isMaskBoxKw(tk) || eqlCI(tk, "no-clip")) {
                if (box_cnt >= 2) return false;
                if (box_cnt == 0) appendLower(&box0, tk)?
                else appendLower(&box1, tk)?;
                box_cnt += 1;
            } else if (isPosKw(tk) || isLengthOrPct(tk, true)) {
                if (pos_buf.len > 0) pos_buf.appendByte(' ')?;
                pos_buf.appendSlice(normZeroPx(tk))?;
            } else {
                return false;
            }
        }

        if (li > 0) {
            imgs.appendSlice(", ")?; poss.appendSlice(", ")?; sizes.appendSlice(", ")?;
            reps.appendSlice(", ")?; origs.appendSlice(", ")?; clips.appendSlice(", ")?;
            comps.appendSlice(", ")?; modes.appendSlice(", ")?;
        }
        imgs.appendSlice(img.asSlice())?;
        poss.appendSlice(if (pos_buf.len > 0) pos_buf.asSlice() else "0% 0%")?;
        sizes.appendSlice(if (size_buf.len > 0) size_buf.asSlice() else "auto")?;
        reps.appendSlice(if (rep_buf.len > 0) rep_buf.asSlice() else "repeat")?;
        if (box_cnt == 0) {
            origs.appendSlice("border-box")?;
            clips.appendSlice("border-box")?;
        } else if (box_cnt == 1) {
            if (std.mem.eql(u8, box0.asSlice(), "no-clip")) {
                origs.appendSlice("border-box")?;
                clips.appendSlice("no-clip")?;
            } else {
                origs.appendSlice(box0.asSlice())?;
                clips.appendSlice(box0.asSlice())?;
            }
        } else {
            origs.appendSlice(box0.asSlice())?;
            clips.appendSlice(box1.asSlice())?;
        }
        comps.appendSlice(comp.asSlice())?;
        modes.appendSlice(mode.asSlice())?;
    }

    out_pairs.pushPair("mask-image", imgs.asSlice())?;
    out_pairs.pushPair("mask-position", poss.asSlice())?;
    out_pairs.pushPair("mask-size", sizes.asSlice())?;
    out_pairs.pushPair("mask-repeat", reps.asSlice())?;
    out_pairs.pushPair("mask-origin", origs.asSlice())?;
    out_pairs.pushPair("mask-clip", clips.asSlice())?;
    out_pairs.pushPair("mask-composite", comps.asSlice())?;
    out_pairs.pushPair("mask-mode", modes.asSlice())?;
    return true;
}

fn expandGridTemplate(alloc: std.mem.Allocator, val: []const u8, out_pairs: *CssLonghandList): bool! {
    const t = trimWs(val);
    if (eqlCI(t, "none")) {
        out_pairs.pushPair("grid-template-rows", "none")?;
        out_pairs.pushPair("grid-template-columns", "none")?;
        out_pairs.pushPair("grid-template-areas", "none")?;
        return true;
    }
    let parts = splitTopLevelDelim(alloc, t, '/')?;
    if (parts.len == 0 || parts.len > 2) return false;
    const has_quotes = std.mem.indexOfScalar(u8, parts.items[0], '"') != null ||
        std.mem.indexOfScalar(u8, parts.items[0], '\'') != null;
    if (!has_quotes) {
        if (parts.len != 2 || parts.items[0].len == 0 || parts.items[1].len == 0) return false;
        out_pairs.pushPair("grid-template-rows", parts.items[0])?;
        out_pairs.pushPair("grid-template-columns", parts.items[1])?;
        out_pairs.pushPair("grid-template-areas", "none")?;
        return true;
    }
    // Area template form: `[line] "a b" [track-size] [line] ... [/ <cols>]`
    let toks = splitCssTokens(alloc, parts.items[0], false)?;
    if (toks.len == 0) return false;
    let rows_out = OwnedBytes.init(alloc);
    let areas_out = OwnedBytes.init(alloc);
    let i: usize = 0;
    let area_rows: usize = 0;
    while (i < toks.len) {
        if (toks.items[i].len >= 2 && toks.items[i][0] == '[') {
            if (rows_out.len > 0) rows_out.appendByte(' ')?;
            rows_out.appendSlice(toks.items[i])?;
            i += 1;
        }
        if (i >= toks.len) break;
        const s_tok = toks.items[i];
        if (s_tok.len < 2 || (s_tok[0] != '"' && s_tok[0] != '\'')) return false;
        if (areas_out.len > 0) areas_out.appendByte(' ')?;
        areas_out.appendSlice(s_tok)?;
        area_rows += 1;
        i += 1;
        let row_sz: []const u8 = "auto";
        if (i < toks.len && toks.items[i][0] != '[' && toks.items[i][0] != '"' && toks.items[i][0] != '\'') {
            row_sz = normZeroPx(toks.items[i]);
            i += 1;
        }
        if (rows_out.len > 0) rows_out.appendByte(' ')?;
        rows_out.appendSlice(row_sz)?;
        if (i < toks.len && toks.items[i][0] == '[') {
            rows_out.appendByte(' ')?;
            rows_out.appendSlice(toks.items[i])?;
            i += 1;
        }
    }
    if (area_rows == 0) return false;
    const cols_str = if (parts.len == 2 && parts.items[1].len > 0) parts.items[1] else "none";
    out_pairs.pushPair("grid-template-rows", rows_out.asSlice())?;
    out_pairs.pushPair("grid-template-columns", cols_str)?;
    out_pairs.pushPair("grid-template-areas", areas_out.asSlice())?;
    return true;
}

fn expandGrid(alloc: std.mem.Allocator, val: []const u8, out_pairs: *CssLonghandList): bool! {
    const t = trimWs(val);
    if (containsCI(t, "auto-flow")) {
        let parts = splitTopLevelDelim(alloc, t, '/')?;
        if (parts.len != 2 || parts.items[0].len == 0 || parts.items[1].len == 0) return false;
        const left_af = containsCI(parts.items[0], "auto-flow");
        const right_af = containsCI(parts.items[1], "auto-flow");
        if (left_af == right_af) return false;
        const af_side = if (left_af) parts.items[0] else parts.items[1];
        const trk_side = if (left_af) parts.items[1] else parts.items[0];
        let af_toks = splitCssTokens(alloc, af_side, false)?;
        let has_af = false;
        let has_dense = false;
        let idx: usize = 0;
        while (idx < af_toks.len && idx < 2) {
            if (eqlCI(af_toks.items[idx], "auto-flow") && !has_af) { has_af = true; idx += 1; }
            else if (eqlCI(af_toks.items[idx], "dense") && !has_dense) { has_dense = true; idx += 1; }
            else break;
        }
        if (!has_af) return false;
        let auto_track = OwnedBytes.init(alloc);
        if (idx < af_toks.len) {
            let k = idx;
            while (k < af_toks.len) : (k += 1) {
                if (k > idx) auto_track.appendByte(' ')?;
                auto_track.appendSlice(af_toks.items[k])?;
            }
        } else {
            auto_track.appendSlice("auto")?;
        }
        if (left_af) {
            out_pairs.pushPair("grid-template-rows", "none")?;
            out_pairs.pushPair("grid-template-columns", trk_side)?;
            out_pairs.pushPair("grid-template-areas", "none")?;
            out_pairs.pushPair("grid-auto-flow", if (has_dense) "row dense" else "row")?;
            out_pairs.pushPair("grid-auto-rows", auto_track.asSlice())?;
            out_pairs.pushPair("grid-auto-columns", "auto")?;
        } else {
            out_pairs.pushPair("grid-template-rows", trk_side)?;
            out_pairs.pushPair("grid-template-columns", "none")?;
            out_pairs.pushPair("grid-template-areas", "none")?;
            out_pairs.pushPair("grid-auto-flow", if (has_dense) "column dense" else "column")?;
            out_pairs.pushPair("grid-auto-rows", "auto")?;
            out_pairs.pushPair("grid-auto-columns", auto_track.asSlice())?;
        }
        return true;
    }
    if (!expandGridTemplate(alloc, t, out_pairs)?) return false;
    out_pairs.pushPair("grid-auto-flow", "row")?;
    out_pairs.pushPair("grid-auto-rows", "auto")?;
    out_pairs.pushPair("grid-auto-columns", "auto")?;
    return true;
}

fn expandAnimation(alloc: std.mem.Allocator, val: []const u8, out_pairs: *CssLonghandList): bool! {
    let layers = splitTopLevelDelim(alloc, val, ',')?;
    if (layers.len == 0) return false;
    let durs = OwnedBytes.init(alloc);
    let tfs = OwnedBytes.init(alloc);
    let dels = OwnedBytes.init(alloc);
    let iters = OwnedBytes.init(alloc);
    let dirs = OwnedBytes.init(alloc);
    let fills = OwnedBytes.init(alloc);
    let plays = OwnedBytes.init(alloc);
    let names = OwnedBytes.init(alloc);

    let li: usize = 0;
    while (li < layers.len) : (li += 1) {
        if (layers.items[li].len == 0) return false;
        let toks = splitCssTokens(alloc, layers.items[li], false)?;
        if (toks.len == 0) return false;
        let du: []const u8 = "0s";
        let tf: []const u8 = "ease";
        let dl: []const u8 = "0s";
        let it: []const u8 = "1";
        let dr: []const u8 = "normal";
        let fl: []const u8 = "none";
        let pl: []const u8 = "running";
        let nm: []const u8 = "none";
        let seen_time: usize = 0;
        let seen_tf = false;
        let seen_it = false;
        let seen_dr = false;
        let seen_fl = false;
        let seen_pl = false;
        let seen_nm = false;

        let ti: usize = 0;
        while (ti < toks.len) : (ti += 1) {
            const tk = toks.items[ti];
            if (!seen_tf && isTimingFnTok(tk)) {
                tf = tk; seen_tf = true;
            } else if (seen_time < 2 && isTimeTok(tk)) {
                if (seen_time == 0) du = tk else dl = tk;
                seen_time += 1;
            } else if (!seen_it && (eqlCI(tk, "infinite") || isNonNegNumber(tk))) {
                it = tk; seen_it = true;
            } else if (!seen_dr && (eqlCI(tk, "normal") || eqlCI(tk, "reverse") || eqlCI(tk, "alternate") || eqlCI(tk, "alternate-reverse"))) {
                dr = tk; seen_dr = true;
            } else if (!seen_fl && (eqlCI(tk, "forwards") || eqlCI(tk, "backwards") || eqlCI(tk, "both"))) {
                fl = tk; seen_fl = true;
            } else if (!seen_pl && (eqlCI(tk, "running") || eqlCI(tk, "paused"))) {
                pl = tk; seen_pl = true;
            } else if (!seen_nm) {
                nm = if (eqlCI(tk, "none")) "none" else tk;
                seen_nm = true;
            } else {
                return false;
            }
        }
        if (li > 0) {
            durs.appendSlice(", ")?; tfs.appendSlice(", ")?; dels.appendSlice(", ")?;
            iters.appendSlice(", ")?; dirs.appendSlice(", ")?; fills.appendSlice(", ")?;
            plays.appendSlice(", ")?; names.appendSlice(", ")?;
        }
        durs.appendSlice(du)?; tfs.appendSlice(tf)?; dels.appendSlice(dl)?;
        iters.appendSlice(it)?; dirs.appendSlice(dr)?; fills.appendSlice(fl)?;
        plays.appendSlice(pl)?; names.appendSlice(nm)?;
    }

    out_pairs.pushPair("animation-duration", durs.asSlice())?;
    out_pairs.pushPair("animation-timing-function", tfs.asSlice())?;
    out_pairs.pushPair("animation-delay", dels.asSlice())?;
    out_pairs.pushPair("animation-iteration-count", iters.asSlice())?;
    out_pairs.pushPair("animation-direction", dirs.asSlice())?;
    out_pairs.pushPair("animation-fill-mode", fills.asSlice())?;
    out_pairs.pushPair("animation-play-state", plays.asSlice())?;
    out_pairs.pushPair("animation-name", names.asSlice())?;
    return true;
}

fn expandTransition(alloc: std.mem.Allocator, val: []const u8, out_pairs: *CssLonghandList): bool! {
    let layers = splitTopLevelDelim(alloc, val, ',')?;
    if (layers.len == 0) return false;
    let props = OwnedBytes.init(alloc);
    let durs = OwnedBytes.init(alloc);
    let tfs = OwnedBytes.init(alloc);
    let dels = OwnedBytes.init(alloc);
    let behs = OwnedBytes.init(alloc);

    let li: usize = 0;
    while (li < layers.len) : (li += 1) {
        if (layers.items[li].len == 0) return false;
        let toks = splitCssTokens(alloc, layers.items[li], false)?;
        if (toks.len == 0) return false;
        let pr: []const u8 = "all";
        let du: []const u8 = "0s";
        let tf: []const u8 = "ease";
        let dl: []const u8 = "0s";
        let bh: []const u8 = "normal";
        let seen_time: usize = 0;
        let seen_tf = false;
        let seen_bh = false;
        let seen_pr = false;

        let ti: usize = 0;
        while (ti < toks.len) : (ti += 1) {
            const tk = toks.items[ti];
            if (!seen_bh && (eqlCI(tk, "normal") || eqlCI(tk, "allow-discrete"))) {
                bh = if (eqlCI(tk, "allow-discrete")) "allow-discrete" else "normal";
                seen_bh = true;
            } else if (!seen_tf && isTimingFnTok(tk)) {
                tf = tk; seen_tf = true;
            } else if (seen_time < 2 && (isZeroNumberStr(tk) || isTimeTok(tk))) {
                const tv = if (isZeroNumberStr(tk)) "0s" else tk;
                if (seen_time == 0) du = tv else dl = tv;
                seen_time += 1;
            } else if (!seen_pr) {
                pr = if (eqlCI(tk, "all")) "all" else if (eqlCI(tk, "none")) "none" else tk;
                seen_pr = true;
            } else {
                return false;
            }
        }
        if (li > 0) {
            props.appendSlice(", ")?; durs.appendSlice(", ")?; tfs.appendSlice(", ")?;
            dels.appendSlice(", ")?; behs.appendSlice(", ")?;
        }
        props.appendSlice(pr)?; durs.appendSlice(du)?; tfs.appendSlice(tf)?;
        dels.appendSlice(dl)?; behs.appendSlice(bh)?;
    }

    out_pairs.pushPair("transition-property", props.asSlice())?;
    out_pairs.pushPair("transition-duration", durs.asSlice())?;
    out_pairs.pushPair("transition-timing-function", tfs.asSlice())?;
    out_pairs.pushPair("transition-delay", dels.asSlice())?;
    out_pairs.pushPair("transition-behavior", behs.asSlice())?;
    return true;
}

// ============================================================================
// 5. Public Shorthand Expansion Entry Point
// ============================================================================

/// Expands a CSS shorthand property/value into its WPT CSSOM longhands.
/// Clears `out_pairs` first; returns `false` (leaving `out_pairs` empty) if
/// `prop` is not a shorthand or `val` cannot be validly expanded.
pub fn expandCssShorthand(
    alloc: std.mem.Allocator,
    prop: []const u8,
    val: []const u8,
    out_pairs: *CssLonghandList,
): bool! {
    out_pairs.clear();
    const p = trimWs(prop);
    const v = trimWs(val);
    const longhands = getCssShorthandLonghands(p);
    if (longhands.len == 0 || v.len == 0) return false;
    if (hasImportantMarker(v) || hasVarFunc(v) || !hasBalancedDelims(v)) return false;

    // CSS-wide keywords expand uniformly to every longhand
    if (isCssWideKw(v)) {
        const kw = canonicalWideKw(v);
        let i: usize = 0;
        while (i < longhands.len) : (i += 1) {
            out_pairs.pushPair(longhands[i], kw)?;
        }
        return true;
    }

    // 4-side box spacing shorthands
    if (eqlCI(p, "margin") || eqlCI(p, "padding") || eqlCI(p, "inset") ||
        eqlCI(p, "scroll-margin") || eqlCI(p, "scroll-padding")) {
        let toks = splitCssTokens(alloc, v, false)?;
        const edges = expand4EdgeSlices(toks.items) ?? return false;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            out_pairs.pushPair(longhands[i], normZeroPx(edges[i]))?;
        }
        return true;
    }

    // 2-side logical spacing shorthands
    if (eqlCI(p, "margin-block") || eqlCI(p, "margin-inline") ||
        eqlCI(p, "padding-block") || eqlCI(p, "padding-inline") ||
        eqlCI(p, "inset-block") || eqlCI(p, "inset-inline") ||
        eqlCI(p, "scroll-margin-block") || eqlCI(p, "scroll-margin-inline") ||
        eqlCI(p, "scroll-padding-block") || eqlCI(p, "scroll-padding-inline")) {
        let toks = splitCssTokens(alloc, v, false)?;
        if (toks.len < 1 || toks.len > 2) return false;
        const s0 = normZeroPx(toks.items[0]);
        const s1 = if (toks.len == 2) normZeroPx(toks.items[1]) else s0;
        out_pairs.pushPair(longhands[0], s0)?;
        out_pairs.pushPair(longhands[1], s1)?;
        return true;
    }

    // border-width / border-style / border-color (4 sides)
    if (eqlCI(p, "border-width") || eqlCI(p, "border-style") || eqlCI(p, "border-color")) {
        let toks = splitCssTokens(alloc, v, false)?;
        const edges = expand4EdgeSlices(toks.items) ?? return false;
        const is_w = eqlCI(p, "border-width");
        const is_st = eqlCI(p, "border-style");
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (is_w && !isBorderWidthTok(edges[i])) { out_pairs.clear(); return false; }
            if (is_st && !isBorderStyleKw(edges[i])) { out_pairs.clear(); return false; }
            out_pairs.pushPair(longhands[i], if (is_w) normZeroPx(edges[i]) else edges[i])?;
        }
        return true;
    }

    // Logical border-block/inline-{width,style,color}
    if (eqlCI(p, "border-block-width") || eqlCI(p, "border-inline-width") ||
        eqlCI(p, "border-block-style") || eqlCI(p, "border-inline-style") ||
        eqlCI(p, "border-block-color") || eqlCI(p, "border-inline-color")) {
        let toks = splitCssTokens(alloc, v, false)?;
        if (toks.len < 1 || toks.len > 2) return false;
        const is_w = endsWithCI(p, "-width");
        const s0 = if (is_w) normZeroPx(toks.items[0]) else toks.items[0];
        const s1 = if (toks.len == 2) (if (is_w) normZeroPx(toks.items[1]) else toks.items[1]) else s0;
        out_pairs.pushPair(longhands[0], s0)?;
        out_pairs.pushPair(longhands[1], s1)?;
        return true;
    }

    // border-radius
    if (eqlCI(p, "border-radius")) {
        if (!expandBorderRadius(alloc, v, out_pairs)?) { out_pairs.clear(); return false; }
        return true;
    }

    // border (all 4 sides + border-image reset)
    if (eqlCI(p, "border")) {
        const tri_opt = parseBorderTriple(alloc, v, false)?;
        const tri = tri_opt ?? return false;
        let i: usize = 0;
        while (i < 12) : (i += 3) {
            out_pairs.pushPair(SH_BORDER[i], tri.width.asSlice())?;
            out_pairs.pushPair(SH_BORDER[i + 1], tri.style.asSlice())?;
            out_pairs.pushPair(SH_BORDER[i + 2], tri.color.asSlice())?;
        }
        out_pairs.pushPair("border-image-source", "none")?;
        out_pairs.pushPair("border-image-slice", "100%")?;
        out_pairs.pushPair("border-image-width", "1")?;
        out_pairs.pushPair("border-image-outset", "0")?;
        out_pairs.pushPair("border-image-repeat", "stretch")?;
        return true;
    }

    // Single-side physical/logical border & column-rule
    if (eqlCI(p, "border-top") || eqlCI(p, "border-right") || eqlCI(p, "border-bottom") || eqlCI(p, "border-left") ||
        eqlCI(p, "border-block-start") || eqlCI(p, "border-block-end") ||
        eqlCI(p, "border-inline-start") || eqlCI(p, "border-inline-end") ||
        eqlCI(p, "column-rule")) {
        const tri_opt = parseBorderTriple(alloc, v, false)?;
        const tri = tri_opt ?? return false;
        out_pairs.pushPair(longhands[0], tri.width.asSlice())?;
        out_pairs.pushPair(longhands[1], tri.style.asSlice())?;
        out_pairs.pushPair(longhands[2], tri.color.asSlice())?;
        return true;
    }

    // border-block / border-inline (2 logical sides)
    if (eqlCI(p, "border-block") || eqlCI(p, "border-inline")) {
        const tri_opt = parseBorderTriple(alloc, v, false)?;
        const tri = tri_opt ?? return false;
        out_pairs.pushPair(longhands[0], tri.width.asSlice())?;
        out_pairs.pushPair(longhands[1], tri.style.asSlice())?;
        out_pairs.pushPair(longhands[2], tri.color.asSlice())?;
        out_pairs.pushPair(longhands[3], tri.width.asSlice())?;
        out_pairs.pushPair(longhands[4], tri.style.asSlice())?;
        out_pairs.pushPair(longhands[5], tri.color.asSlice())?;
        return true;
    }

    // outline (order matches SH_OUTLINE: color, style, width)
    if (eqlCI(p, "outline")) {
        const tri_opt = parseBorderTriple(alloc, v, true)?;
        const tri = tri_opt ?? return false;
        out_pairs.pushPair("outline-color", tri.color.asSlice())?;
        out_pairs.pushPair("outline-style", tri.style.asSlice())?;
        out_pairs.pushPair("outline-width", tri.width.asSlice())?;
        return true;
    }

    // background
    if (eqlCI(p, "background")) {
        if (!expandBackground(alloc, v, out_pairs)?) { out_pairs.clear(); return false; }
        return true;
    }

    // font
    if (eqlCI(p, "font")) {
        if (!expandFont(alloc, v, out_pairs)?) { out_pairs.clear(); return false; }
        return true;
    }

    // flex
    if (eqlCI(p, "flex")) {
        if (!expandFlex(alloc, v, out_pairs)?) { out_pairs.clear(); return false; }
        return true;
    }

    // flex-flow
    if (eqlCI(p, "flex-flow")) {
        let toks = splitCssTokens(alloc, v, false)?;
        if (toks.len < 1 || toks.len > 2) return false;
        let dir = OwnedBytes.fromSlice(alloc, "row")?;
        let wrap = OwnedBytes.fromSlice(alloc, "nowrap")?;
        let has_dir = false;
        let has_wrap = false;
        let i: usize = 0;
        while (i < toks.len) : (i += 1) {
            if (isFlexDirKw(toks.items[i])) {
                if (has_dir) return false;
                has_dir = true;
                dir.clear();
                appendLower(&dir, toks.items[i])?;
            } else if (isFlexWrapKw(toks.items[i])) {
                if (has_wrap) return false;
                has_wrap = true;
                wrap.clear();
                appendLower(&wrap, toks.items[i])?;
            } else {
                return false;
            }
        }
        out_pairs.pushPair("flex-direction", dir.asSlice())?;
        out_pairs.pushPair("flex-wrap", wrap.asSlice())?;
        return true;
    }

    // gap / grid-gap
    if (eqlCI(p, "gap") || eqlCI(p, "grid-gap")) {
        let toks = splitCssTokens(alloc, v, false)?;
        if (toks.len < 1 || toks.len > 2) return false;
        let i: usize = 0;
        while (i < toks.len) : (i += 1) {
            if (!eqlCI(toks.items[i], "normal") && !isLengthOrPct(toks.items[i], false)) return false;
        }
        const g0 = if (eqlCI(toks.items[0], "normal")) "normal" else normZeroPx(toks.items[0]);
        const g1 = if (toks.len == 2) (if (eqlCI(toks.items[1], "normal")) "normal" else normZeroPx(toks.items[1])) else g0;
        out_pairs.pushPair("row-gap", g0)?;
        out_pairs.pushPair("column-gap", g1)?;
        return true;
    }

    // place-content / place-items / place-self
    if (eqlCI(p, "place-content") || eqlCI(p, "place-items") || eqlCI(p, "place-self")) {
        if (!expandPlace(alloc, p, v, out_pairs)?) { out_pairs.clear(); return false; }
        return true;
    }

    // overflow / overscroll-behavior
    if (eqlCI(p, "overflow") || eqlCI(p, "overscroll-behavior")) {
        let toks = splitCssTokens(alloc, v, false)?;
        if (toks.len < 1 || toks.len > 2) return false;
        const is_ov = eqlCI(p, "overflow");
        let i: usize = 0;
        while (i < toks.len) : (i += 1) {
            const ok = if (is_ov) isOverflowKw(toks.items[i]) else isOverscrollKw(toks.items[i]);
            if (!ok) return false;
        }
        let v0 = toLowerOwned(alloc, toks.items[0])?;
        let v1 = toLowerOwned(alloc, if (toks.len == 2) toks.items[1] else toks.items[0])?;
        out_pairs.pushPair(longhands[0], v0.asSlice())?;
        out_pairs.pushPair(longhands[1], v1.asSlice())?;
        return true;
    }

    // grid-column / grid-row
    if (eqlCI(p, "grid-column") || eqlCI(p, "grid-row")) {
        let segs = splitTopLevelDelim(alloc, v, '/')?;
        if (segs.len < 1 || segs.len > 2) return false;
        if (!isValidGridLineSegment(alloc, segs.items[0])?) return false;
        let s0 = normalizeGridLineSegment(alloc, segs.items[0])?;
        let s1 = OwnedBytes.init(alloc);
        if (segs.len == 2) {
            if (!isValidGridLineSegment(alloc, segs.items[1])?) return false;
            let norm1 = normalizeGridLineSegment(alloc, segs.items[1])?;
            s1.appendSlice(norm1.asSlice())?;
        } else if (isPureGridIdent(s0.asSlice())) {
            s1.appendSlice(s0.asSlice())?;
        } else {
            s1.appendSlice("auto")?;
        }
        out_pairs.pushPair(longhands[0], s0.asSlice())?;
        out_pairs.pushPair(longhands[1], s1.asSlice())?;
        return true;
    }

    // grid-area
    if (eqlCI(p, "grid-area")) {
        let segs = splitTopLevelDelim(alloc, v, '/')?;
        if (segs.len < 1 || segs.len > 4) return false;
        let i: usize = 0;
        while (i < segs.len) : (i += 1) {
            if (!isValidGridLineSegment(alloc, segs.items[i])?) return false;
        }
        let r1 = normalizeGridLineSegment(alloc, segs.items[0])?;
        let c1 = if (segs.len >= 2)
            normalizeGridLineSegment(alloc, segs.items[1])?
        else if (isPureGridIdent(r1.asSlice()))
            OwnedBytes.fromSlice(alloc, r1.asSlice())?
        else
            OwnedBytes.fromSlice(alloc, "auto")?;
        let r2 = if (segs.len >= 3)
            normalizeGridLineSegment(alloc, segs.items[2])?
        else if (isPureGridIdent(r1.asSlice()))
            OwnedBytes.fromSlice(alloc, r1.asSlice())?
        else
            OwnedBytes.fromSlice(alloc, "auto")?;
        let c2 = if (segs.len >= 4)
            normalizeGridLineSegment(alloc, segs.items[3])?
        else if (isPureGridIdent(c1.asSlice()))
            OwnedBytes.fromSlice(alloc, c1.asSlice())?
        else
            OwnedBytes.fromSlice(alloc, "auto")?;
        out_pairs.pushPair("grid-row-start", r1.asSlice())?;
        out_pairs.pushPair("grid-column-start", c1.asSlice())?;
        out_pairs.pushPair("grid-row-end", r2.asSlice())?;
        out_pairs.pushPair("grid-column-end", c2.asSlice())?;
        return true;
    }

    // grid-template
    if (eqlCI(p, "grid-template")) {
        if (!expandGridTemplate(alloc, v, out_pairs)?) { out_pairs.clear(); return false; }
        return true;
    }

    // grid
    if (eqlCI(p, "grid")) {
        if (!expandGrid(alloc, v, out_pairs)?) { out_pairs.clear(); return false; }
        return true;
    }

    // text-decoration
    if (eqlCI(p, "text-decoration")) {
        let toks = splitCssTokens(alloc, v, false)?;
        if (toks.len == 0) return false;
        let lines = OwnedBytes.init(alloc);
        let style = OwnedBytes.fromSlice(alloc, "solid")?;
        let thick = OwnedBytes.fromSlice(alloc, "auto")?;
        let col = OwnedBytes.fromSlice(alloc, "currentcolor")?;
        let has_style = false;
        let has_thick = false;
        let has_col = false;
        let i: usize = 0;
        while (i < toks.len) : (i += 1) {
            const tk = toks.items[i];
            if (eqlCI(tk, "none") || eqlCI(tk, "underline") || eqlCI(tk, "overline") ||
                eqlCI(tk, "line-through") || eqlCI(tk, "blink") ||
                eqlCI(tk, "spelling-error") || eqlCI(tk, "grammar-error")) {
                if (lines.len > 0) lines.appendByte(' ')?;
                appendLower(&lines, tk)?;
            } else if (eqlCI(tk, "solid") || eqlCI(tk, "double") || eqlCI(tk, "dotted") ||
                eqlCI(tk, "dashed") || eqlCI(tk, "wavy")) {
                if (has_style) return false;
                has_style = true;
                style.clear();
                appendLower(&style, tk)?;
            } else if (eqlCI(tk, "auto") || eqlCI(tk, "from-font") || isLengthOrPct(tk, false)) {
                if (has_thick) return false;
                has_thick = true;
                thick.clear();
                if (eqlCI(tk, "auto") || eqlCI(tk, "from-font")) appendLower(&thick, tk)?
                else thick.appendSlice(normZeroPx(tk))?;
            } else {
                if (has_col) return false;
                has_col = true;
                col.clear();
                col.appendSlice(tk)?;
            }
        }
        out_pairs.pushPair("text-decoration-line", if (lines.len > 0) lines.asSlice() else "none")?;
        out_pairs.pushPair("text-decoration-style", style.asSlice())?;
        out_pairs.pushPair("text-decoration-thickness", thick.asSlice())?;
        out_pairs.pushPair("text-decoration-color", col.asSlice())?;
        return true;
    }

    // list-style
    if (eqlCI(p, "list-style")) {
        let toks = splitCssTokens(alloc, v, false)?;
        if (toks.len == 0 || toks.len > 3) return false;
        let pos = OwnedBytes.fromSlice(alloc, "outside")?;
        let img = OwnedBytes.fromSlice(alloc, "none")?;
        let typ = OwnedBytes.fromSlice(alloc, "disc")?;
        let has_pos = false;
        let has_img = false;
        let has_typ = false;
        let none_cnt: usize = 0;
        let i: usize = 0;
        while (i < toks.len) : (i += 1) {
            const tk = toks.items[i];
            if ((eqlCI(tk, "inside") || eqlCI(tk, "outside")) && !has_pos) {
                has_pos = true;
                pos.clear();
                appendLower(&pos, tk)?;
            } else if (eqlCI(tk, "none")) {
                none_cnt += 1;
                if (none_cnt > 2) return false;
            } else if (isImageTok(tk)) {
                if (has_img) return false;
                has_img = true;
                img.clear();
                img.appendSlice(tk)?;
            } else {
                if (has_typ) return false;
                has_typ = true;
                typ.clear();
                typ.appendSlice(tk)?;
            }
        }
        if (none_cnt >= 2) {
            img.clear(); img.appendSlice("none")?;
            typ.clear(); typ.appendSlice("none")?;
        } else if (none_cnt == 1 && !has_typ) {
            typ.clear(); typ.appendSlice("none")?;
        }
        out_pairs.pushPair("list-style-position", pos.asSlice())?;
        out_pairs.pushPair("list-style-image", img.asSlice())?;
        out_pairs.pushPair("list-style-type", typ.asSlice())?;
        return true;
    }

    // columns
    if (eqlCI(p, "columns")) {
        let toks = splitCssTokens(alloc, v, false)?;
        if (toks.len < 1 || toks.len > 2) return false;
        let cw = OwnedBytes.fromSlice(alloc, "auto")?;
        let cc = OwnedBytes.fromSlice(alloc, "auto")?;
        let has_w = false;
        let has_c = false;
        let i: usize = 0;
        while (i < toks.len) : (i += 1) {
            const tk = toks.items[i];
            if (eqlCI(tk, "auto")) continue;
            if (iv := std.fmt.parseInt(i64, tk, 10) catch null) {
                if (iv <= 0) {
                    if (iv == 0 && !has_w) {
                        has_w = true;
                        cw.clear();
                        cw.appendSlice("0px")?;
                    } else {
                        return false;
                    }
                } else {
                    if (has_c) return false;
                    has_c = true;
                    cc.clear();
                    cc.appendSlice(tk)?;
                }
            } else if (isLengthOrPct(tk, false)) {
                if (has_w) return false;
                has_w = true;
                cw.clear();
                cw.appendSlice(normZeroPx(tk))?;
            } else {
                return false;
            }
        }
        out_pairs.pushPair("column-width", cw.asSlice())?;
        out_pairs.pushPair("column-count", cc.asSlice())?;
        return true;
    }

    // animation
    if (eqlCI(p, "animation")) {
        if (!expandAnimation(alloc, v, out_pairs)?) { out_pairs.clear(); return false; }
        return true;
    }

    // transition
    if (eqlCI(p, "transition")) {
        if (!expandTransition(alloc, v, out_pairs)?) { out_pairs.clear(); return false; }
        return true;
    }

    // mask
    if (eqlCI(p, "mask")) {
        if (!expandMask(alloc, v, out_pairs)?) { out_pairs.clear(); return false; }
        return true;
    }

    // container
    if (eqlCI(p, "container")) {
        let parts = splitTopLevelDelim(alloc, v, '/')?;
        if (parts.len < 1 || parts.len > 2 || parts.items[0].len == 0) return false;
        out_pairs.pushPair("container-name", parts.items[0])?;
        if (parts.len == 2) {
            if (parts.items[1].len == 0) return false;
            let ct = toLowerOwned(alloc, parts.items[1])?;
            out_pairs.pushPair("container-type", ct.asSlice())?;
        } else {
            out_pairs.pushPair("container-type", "normal")?;
        }
        return true;
    }

    return false;
}

// ============================================================================
// 6. Public CSSOM Shorthand Reverse-Serialization Engine
// ============================================================================

fn lookupLonghand(longhands: []const CssLonghandSlice, target: []const u8): ([]const u8)? {
    let i: usize = longhands.len;
    while (i > 0) {
        i -= 1;
        if (eqlCI(trimWs(longhands[i].prop), target)) {
            return trimWs(longhands[i].val);
        }
    }
    return null;
}

fn validateAndCollectRequired(
    alloc: std.mem.Allocator,
    longhands: []const CssLonghandSlice,
    required: []const []const u8,
    allow_empty_idx: usize?,
): ManagedVec<[]const u8>?! {
    let out = ManagedVec<[]const u8>.init(alloc);
    out.reserve(required.len)?;
    let i: usize = 0;
    while (i < required.len) : (i += 1) {
        const val = lookupLonghand(longhands, required[i]) ?? return null;
        if (val.len == 0) {
            if (allow_empty_idx == null || allow_empty_idx.? != i) return null;
        }
        if (hasImportantMarker(val) || hasVarFunc(val)) return null;
        out.appendAssumeCapacity(val);
    }
    return out;
}

fn checkUniformWideKw(vals: []const []const u8): ([]const u8)? {
    if (vals.len == 0) return null;
    let wide_cnt: usize = 0;
    let i: usize = 0;
    while (i < vals.len) : (i += 1) {
        if (isCssWideKw(vals[i])) wide_cnt += 1;
    }
    if (wide_cnt == 0) return null;
    if (wide_cnt != vals.len) return "MIXED";
    let k: usize = 1;
    while (k < vals.len) : (k += 1) {
        if (!eqlCI(vals[k], vals[0])) return "MIXED";
    }
    return canonicalWideKw(vals[0]);
}

fn serializeBorderLikeTriple(alloc: std.mem.Allocator, w: []const u8, st: []const u8, col: []const u8, is_outline: bool): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    const col_def = eqlCI(col, "currentcolor") || (is_outline && eqlCI(col, "invert"));
    const st_def = eqlCI(st, "none");
    const w_def = eqlCI(w, "medium");

    if (is_outline) {
        if (!col_def) out.appendSlice(col)?;
        if (!st_def) {
            if (out.len > 0) out.appendByte(' ')?;
            out.appendSlice(st)?;
        }
        if (!w_def) {
            if (out.len > 0) out.appendByte(' ')?;
            out.appendSlice(w)?;
        }
        if (out.len == 0) out.appendSlice("none")?;
        return out;
    }

    if (!w_def) out.appendSlice(w)?;
    if (!st_def) {
        if (out.len > 0) out.appendByte(' ')?;
        out.appendSlice(st)?;
    }
    if (!col_def) {
        if (out.len > 0) out.appendByte(' ')?;
        out.appendSlice(col)?;
    }
    if (out.len == 0) out.appendSlice("none")?;
    return out;
}

fn serializeGridTemplateVals(alloc: std.mem.Allocator, r: []const u8, c: []const u8, a: []const u8): OwnedBytes?! {
    if (eqlCI(a, "none")) {
        if (eqlCI(r, "none") && eqlCI(c, "none")) {
            return OwnedBytes.fromSlice(alloc, "none")?;
        }
        let out = OwnedBytes.init(alloc);
        out.appendSlice(r)?;
        out.appendSlice(" / ")?;
        out.appendSlice(c)?;
        return out;
    }
    if (eqlCI(r, "none") || containsCI(r, "repeat(") || containsCI(c, "repeat(")) return null;
    let a_toks = splitCssTokens(alloc, a, false)?;
    let r_toks = splitCssTokens(alloc, r, false)?;
    let track_cnt: usize = 0;
    let ri: usize = 0;
    while (ri < r_toks.len) : (ri += 1) {
        if (r_toks.items[ri].len > 0 && r_toks.items[ri][0] != '[') track_cnt += 1;
    }
    if (track_cnt != a_toks.len) return null;

    let out = OwnedBytes.init(alloc);
    let ai: usize = 0;
    ri = 0;
    while (ai < a_toks.len) {
        if (ri < r_toks.len && r_toks.items[ri].len > 0 && r_toks.items[ri][0] == '[') {
            if (out.len > 0) out.appendByte(' ')?;
            out.appendSlice(r_toks.items[ri])?;
            ri += 1;
        }
        if (out.len > 0) out.appendByte(' ')?;
        out.appendSlice(a_toks.items[ai])?;
        ai += 1;
        if (ri < r_toks.len && r_toks.items[ri].len > 0 && r_toks.items[ri][0] != '[') {
            const sz = r_toks.items[ri];
            ri += 1;
            if (!eqlCI(sz, "auto")) {
                out.appendByte(' ')?;
                out.appendSlice(sz)?;
            }
        }
    }
    while (ri < r_toks.len) : (ri += 1) {
        if (out.len > 0) out.appendByte(' ')?;
        out.appendSlice(r_toks.items[ri])?;
    }
    if (!eqlCI(c, "none")) {
        out.appendSlice(" / ")?;
        out.appendSlice(c)?;
    }
    return out;
}

/// Serializes a set of CSS longhand declarations back into the shortest valid WPT CSSOM
/// shorthand string. Returns `null` when required longhands are missing, values contain
/// incompatible `!important`/`var()`/mixed CSS-wide keywords, or the combination cannot
/// be faithfully represented by the shorthand.
pub fn serializeCssShorthand(
    alloc: std.mem.Allocator,
    prop: []const u8,
    longhands: []const CssLonghandSlice,
): OwnedBytes?! {
    const p = trimWs(prop);
    const req = getCssShorthandLonghands(p);
    if (req.len == 0) return null;

    // Special optional-tail handling for border (12 core + 5 optional border-image-*),
    // font (7 core + 6 optional font-variant-*), transition (4 core + 1 optional behavior).
    let core_req = req;
    let is_border = eqlCI(p, "border");
    let is_font = eqlCI(p, "font");
    let is_transition = eqlCI(p, "transition");
    if (is_border) core_req = SH_BORDER[0..12]
    else if (is_font) core_req = SH_FONT[0..7]
    else if (is_transition) core_req = SH_TRANSITION[0..4];

    const allow_empty: usize? = if (is_font) 4 else null;
    const vals_opt = validateAndCollectRequired(alloc, longhands, core_req, allow_empty)?;
    let vals = vals_opt ?? return null;

    // Validate optional extra longhands if present
    if (is_border) {
        const bi_names: []const []const u8 = SH_BORDER[12..17];
        const bi_defs: [5][]const u8 = [ "none", "100%", "1", "0", "stretch" ];
        const wide = checkUniformWideKw(vals.items);
        let k: usize = 0;
        while (k < 5) : (k += 1) {
            if (ov := lookupLonghand(longhands, bi_names[k])) {
                if (hasImportantMarker(ov) || hasVarFunc(ov)) return null;
                if (w := wide) {
                    if (std.mem.eql(u8, w, "MIXED") || !eqlCI(ov, w)) return null;
                } else {
                    if (isCssWideKw(ov) || !eqlCI(ov, bi_defs[k])) return null;
                }
            }
        }
    } else if (is_font) {
        const wide = checkUniformWideKw(vals.items);
        let k: usize = 7;
        while (k < 13) : (k += 1) {
            if (ov := lookupLonghand(longhands, SH_FONT[k])) {
                if (hasImportantMarker(ov) || hasVarFunc(ov)) return null;
                if (w := wide) {
                    if (std.mem.eql(u8, w, "MIXED") || !eqlCI(ov, w)) return null;
                } else {
                    if (isCssWideKw(ov) || !eqlCI(ov, "normal")) return null;
                }
            }
        }
    } else if (eqlCI(p, "animation")) {
        const opt_names: [3][]const u8 = [ "animation-timeline", "animation-range-start", "animation-range-end" ];
        const opt_defs: [3][]const u8 = [ "auto", "normal", "normal" ];
        const wide = checkUniformWideKw(vals.items);
        let k: usize = 0;
        while (k < 3) : (k += 1) {
            if (ov := lookupLonghand(longhands, opt_names[k])) {
                if (hasImportantMarker(ov) || hasVarFunc(ov)) return null;
                if (w := wide) {
                    if (std.mem.eql(u8, w, "MIXED") || !eqlCI(ov, w)) return null;
                } else if (isCssWideKw(ov) || !eqlCI(ov, opt_defs[k])) {
                    return null;
                }
            }
        }
    }

    // Uniform vs mixed CSS-wide keyword check
    if (wide := checkUniformWideKw(vals.items)) {
        if (std.mem.eql(u8, wide, "MIXED")) return null;
        if (is_transition) {
            if (beh := lookupLonghand(longhands, "transition-behavior")) {
                if (hasImportantMarker(beh) || hasVarFunc(beh) || !eqlCI(beh, wide)) return null;
            }
        }
        return OwnedBytes.fromSlice(alloc, wide)?;
    }

    // 4-side collapsible shorthands
    if (eqlCI(p, "margin") || eqlCI(p, "padding") || eqlCI(p, "inset") ||
        eqlCI(p, "scroll-margin") || eqlCI(p, "scroll-padding") ||
        eqlCI(p, "border-width") || eqlCI(p, "border-style") || eqlCI(p, "border-color")) {
        let out = OwnedBytes.init(alloc);
        const arr: [4][]const u8 = [ vals.items[0], vals.items[1], vals.items[2], vals.items[3] ];
        appendCollapsed4(&out, arr)?;
        return out;
    }

    // 2-value equal-folding shorthands
    if (eqlCI(p, "gap") || eqlCI(p, "grid-gap") || eqlCI(p, "overflow") || eqlCI(p, "overscroll-behavior") ||
        eqlCI(p, "place-content") || eqlCI(p, "place-items") || eqlCI(p, "place-self") ||
        eqlCI(p, "margin-block") || eqlCI(p, "margin-inline") ||
        eqlCI(p, "padding-block") || eqlCI(p, "padding-inline") ||
        eqlCI(p, "inset-block") || eqlCI(p, "inset-inline") ||
        eqlCI(p, "scroll-margin-block") || eqlCI(p, "scroll-margin-inline") ||
        eqlCI(p, "scroll-padding-block") || eqlCI(p, "scroll-padding-inline") ||
        eqlCI(p, "border-block-width") || eqlCI(p, "border-inline-width") ||
        eqlCI(p, "border-block-style") || eqlCI(p, "border-inline-style") ||
        eqlCI(p, "border-block-color") || eqlCI(p, "border-inline-color")) {
        let out = OwnedBytes.init(alloc);
        if (std.mem.eql(u8, vals.items[0], vals.items[1])) {
            out.appendSlice(vals.items[0])?;
        } else {
            out.appendSlice(vals.items[0])?;
            out.appendByte(' ')?;
            out.appendSlice(vals.items[1])?;
        }
        return out;
    }

    // border-radius
    if (eqlCI(p, "border-radius")) {
        let h: [4][]const u8 = [ "0px", "0px", "0px", "0px" ];
        let v: [4][]const u8 = [ "0px", "0px", "0px", "0px" ];
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let toks = splitCssTokens(alloc, vals.items[i], false)?;
            if (toks.len < 1 || toks.len > 2) return null;
            h[i] = toks.items[0];
            v[i] = if (toks.len == 2) toks.items[1] else toks.items[0];
        }
        let hs = OwnedBytes.init(alloc);
        let vs = OwnedBytes.init(alloc);
        appendCollapsed4(&hs, h)?;
        appendCollapsed4(&vs, v)?;
        if (std.mem.eql(u8, hs.asSlice(), vs.asSlice())) {
            return hs;
        }
        hs.appendSlice(" / ")?;
        hs.appendSlice(vs.asSlice())?;
        return hs;
    }

    // border
    if (is_border) {
        if (!std.mem.eql(u8, vals.items[0], vals.items[3]) || !std.mem.eql(u8, vals.items[0], vals.items[6]) || !std.mem.eql(u8, vals.items[0], vals.items[9]) ||
            !eqlCI(vals.items[1], vals.items[4]) || !eqlCI(vals.items[1], vals.items[7]) || !eqlCI(vals.items[1], vals.items[10]) ||
            !eqlCI(vals.items[2], vals.items[5]) || !eqlCI(vals.items[2], vals.items[8]) || !eqlCI(vals.items[2], vals.items[11])) {
            return null;
        }
        return serializeBorderLikeTriple(alloc, vals.items[0], vals.items[1], vals.items[2], false)?;
    }

    // border-top / right / bottom / left / logical start|end / column-rule
    if (eqlCI(p, "border-top") || eqlCI(p, "border-right") || eqlCI(p, "border-bottom") || eqlCI(p, "border-left") ||
        eqlCI(p, "border-block-start") || eqlCI(p, "border-block-end") ||
        eqlCI(p, "border-inline-start") || eqlCI(p, "border-inline-end") ||
        eqlCI(p, "column-rule")) {
        return serializeBorderLikeTriple(alloc, vals.items[0], vals.items[1], vals.items[2], false)?;
    }

    if (eqlCI(p, "border-block") || eqlCI(p, "border-inline")) {
        if (!std.mem.eql(u8, vals.items[0], vals.items[3]) ||
            !eqlCI(vals.items[1], vals.items[4]) ||
            !eqlCI(vals.items[2], vals.items[5])) {
            return null;
        }
        return serializeBorderLikeTriple(alloc, vals.items[0], vals.items[1], vals.items[2], false)?;
    }

    // outline (vals[0]=color, vals[1]=style, vals[2]=width)
    if (eqlCI(p, "outline")) {
        return serializeBorderLikeTriple(alloc, vals.items[2], vals.items[1], vals.items[0], true)?;
    }

    // flex
    if (eqlCI(p, "flex")) {
        let out = OwnedBytes.init(alloc);
        out.appendSlice(vals.items[0])?;
        out.appendByte(' ')?;
        out.appendSlice(vals.items[1])?;
        out.appendByte(' ')?;
        out.appendSlice(vals.items[2])?;
        return out;
    }

    // flex-flow
    if (eqlCI(p, "flex-flow")) {
        const d = vals.items[0];
        const w = vals.items[1];
        if (eqlCI(d, "row") && eqlCI(w, "nowrap")) return OwnedBytes.fromSlice(alloc, "row")?;
        if (eqlCI(d, "row")) return OwnedBytes.fromSlice(alloc, w)?;
        if (eqlCI(w, "nowrap")) return OwnedBytes.fromSlice(alloc, d)?;
        let out = OwnedBytes.init(alloc);
        out.appendSlice(d)?;
        out.appendByte(' ')?;
        out.appendSlice(w)?;
        return out;
    }

    // grid-column / grid-row
    if (eqlCI(p, "grid-column") || eqlCI(p, "grid-row")) {
        const s = vals.items[0];
        const e = vals.items[1];
        const def_e = if (isPureGridIdent(s)) s else "auto";
        if (std.mem.eql(u8, e, def_e)) return OwnedBytes.fromSlice(alloc, s)?;
        let out = OwnedBytes.init(alloc);
        out.appendSlice(s)?;
        out.appendSlice(" / ")?;
        out.appendSlice(e)?;
        return out;
    }

    // grid-area
    if (eqlCI(p, "grid-area")) {
        const rs = vals.items[0];
        const cs = vals.items[1];
        const re = vals.items[2];
        const ce = vals.items[3];
        const def_cs = if (isPureGridIdent(rs)) rs else "auto";
        const def_re = if (isPureGridIdent(rs)) rs else "auto";
        const def_ce = if (isPureGridIdent(cs)) cs else "auto";
        let out = OwnedBytes.init(alloc);
        out.appendSlice(rs)?;
        if (!std.mem.eql(u8, ce, def_ce)) {
            out.appendSlice(" / ")?; out.appendSlice(cs)?;
            out.appendSlice(" / ")?; out.appendSlice(re)?;
            out.appendSlice(" / ")?; out.appendSlice(ce)?;
        } else if (!std.mem.eql(u8, re, def_re)) {
            out.appendSlice(" / ")?; out.appendSlice(cs)?;
            out.appendSlice(" / ")?; out.appendSlice(re)?;
        } else if (!std.mem.eql(u8, cs, def_cs)) {
            out.appendSlice(" / ")?; out.appendSlice(cs)?;
        }
        return out;
    }

    // grid-template
    if (eqlCI(p, "grid-template")) {
        return serializeGridTemplateVals(alloc, vals.items[0], vals.items[1], vals.items[2])?;
    }

    // grid
    if (eqlCI(p, "grid")) {
        const r = vals.items[0];
        const c = vals.items[1];
        const a = vals.items[2];
        const flow = vals.items[3];
        const ar = vals.items[4];
        const ac = vals.items[5];
        if (eqlCI(flow, "row") && eqlCI(ar, "auto") && eqlCI(ac, "auto")) {
            return serializeGridTemplateVals(alloc, r, c, a)?;
        }
        if (!eqlCI(a, "none")) return null;
        if ((eqlCI(flow, "row") || eqlCI(flow, "row dense") || eqlCI(flow, "dense")) && eqlCI(r, "none") && eqlCI(ac, "auto")) {
            let out = OwnedBytes.init(alloc);
            out.appendSlice("auto-flow")?;
            if (eqlCI(flow, "row dense") || eqlCI(flow, "dense")) out.appendSlice(" dense")?;
            if (!eqlCI(ar, "auto")) { out.appendByte(' ')?; out.appendSlice(ar)?; }
            out.appendSlice(" / ")?;
            out.appendSlice(c)?;
            return out;
        }
        if ((eqlCI(flow, "column") || eqlCI(flow, "column dense")) && eqlCI(c, "none") && eqlCI(ar, "auto")) {
            let out = OwnedBytes.init(alloc);
            out.appendSlice(r)?;
            out.appendSlice(" / auto-flow")?;
            if (eqlCI(flow, "column dense")) out.appendSlice(" dense")?;
            if (!eqlCI(ac, "auto")) { out.appendByte(' ')?; out.appendSlice(ac)?; }
            return out;
        }
        return null;
    }

    // font
    if (is_font) {
        const f_st = vals.items[0];
        const f_var = vals.items[1];
        const f_wt = vals.items[2];
        const f_str = vals.items[3];
        const f_sz = vals.items[4];
        const f_lh = vals.items[5];
        const f_fam = vals.items[6];
        if (!eqlCI(f_var, "normal") && !eqlCI(f_var, "small-caps")) return null;
        if (f_sz.len == 0) {
            if (eqlCI(f_st, "normal") && eqlCI(f_var, "normal") && eqlCI(f_wt, "normal") &&
                eqlCI(f_str, "normal") && eqlCI(f_lh, "normal") && isSystemFontKw(f_fam)) {
                return OwnedBytes.fromSlice(alloc, f_fam)?;
            }
            return null;
        }
        let out = OwnedBytes.init(alloc);
        if (!eqlCI(f_st, "normal")) { out.appendSlice(f_st)?; out.appendByte(' ')?; }
        if (!eqlCI(f_var, "normal")) { out.appendSlice(f_var)?; out.appendByte(' ')?; }
        if (!eqlCI(f_wt, "normal")) { out.appendSlice(f_wt)?; out.appendByte(' ')?; }
        if (!eqlCI(f_str, "normal")) { out.appendSlice(f_str)?; out.appendByte(' ')?; }
        out.appendSlice(f_sz)?;
        if (!eqlCI(f_lh, "normal")) {
            out.appendSlice(" / ")?;
            out.appendSlice(f_lh)?;
        }
        out.appendByte(' ')?;
        out.appendSlice(f_fam)?;
        return out;
    }

    // background
    if (eqlCI(p, "background")) {
        let imgs = splitTopLevelDelim(alloc, vals.items[0], ',')?;
        let poss = splitTopLevelDelim(alloc, vals.items[1], ',')?;
        let szs = splitTopLevelDelim(alloc, vals.items[2], ',')?;
        let reps = splitTopLevelDelim(alloc, vals.items[3], ',')?;
        let atts = splitTopLevelDelim(alloc, vals.items[4], ',')?;
        let origs = splitTopLevelDelim(alloc, vals.items[5], ',')?;
        let clips = splitTopLevelDelim(alloc, vals.items[6], ',')?;
        const n = imgs.len;
        if (n == 0 || poss.len != n || szs.len != n || reps.len != n || atts.len != n || origs.len != n || clips.len != n) {
            return null;
        }
        const col = vals.items[7];
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            let layer = OwnedBytes.init(alloc);
            const img = imgs.items[i];
            const pos = poss.items[i];
            const sz = szs.items[i];
            const rep = reps.items[i];
            const att = atts.items[i];
            const orig = origs.items[i];
            const clip = clips.items[i];
            if (!eqlCI(img, "none")) layer.appendSlice(img)?;
            if (!std.mem.eql(u8, pos, "0% 0%") || !eqlCI(sz, "auto")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(pos)?;
                if (!eqlCI(sz, "auto")) {
                    layer.appendSlice(" / ")?;
                    layer.appendSlice(sz)?;
                }
            }
            if (!eqlCI(rep, "repeat")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(rep)?;
            }
            if (!eqlCI(att, "scroll")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(att)?;
            }
            if (!eqlCI(orig, "padding-box") || !eqlCI(clip, "border-box")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                if (eqlCI(orig, clip)) {
                    layer.appendSlice(orig)?;
                } else {
                    layer.appendSlice(orig)?;
                    layer.appendByte(' ')?;
                    layer.appendSlice(clip)?;
                }
            }
            if (i + 1 == n && col.len > 0 && !eqlCI(col, "transparent") && !std.mem.eql(u8, col, "rgba(0, 0, 0, 0)")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(col)?;
            }
            out.appendSlice(if (layer.len > 0) layer.asSlice() else "none")?;
        }
        return out;
    }

    // mask
    if (eqlCI(p, "mask")) {
        let imgs = splitTopLevelDelim(alloc, vals.items[0], ',')?;
        let poss = splitTopLevelDelim(alloc, vals.items[1], ',')?;
        let szs = splitTopLevelDelim(alloc, vals.items[2], ',')?;
        let reps = splitTopLevelDelim(alloc, vals.items[3], ',')?;
        let origs = splitTopLevelDelim(alloc, vals.items[4], ',')?;
        let clips = splitTopLevelDelim(alloc, vals.items[5], ',')?;
        let comps = splitTopLevelDelim(alloc, vals.items[6], ',')?;
        let modes = splitTopLevelDelim(alloc, vals.items[7], ',')?;
        const n = imgs.len;
        if (n == 0 || poss.len != n || szs.len != n || reps.len != n || origs.len != n || clips.len != n || comps.len != n || modes.len != n) {
            return null;
        }
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            let layer = OwnedBytes.init(alloc);
            if (!eqlCI(imgs.items[i], "none")) layer.appendSlice(imgs.items[i])?;
            if (!std.mem.eql(u8, poss.items[i], "0% 0%") || !eqlCI(szs.items[i], "auto")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(poss.items[i])?;
                if (!eqlCI(szs.items[i], "auto")) {
                    layer.appendSlice(" / ")?;
                    layer.appendSlice(szs.items[i])?;
                }
            }
            if (!eqlCI(reps.items[i], "repeat")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(reps.items[i])?;
            }
            if (eqlCI(origs.items[i], clips.items[i])) {
                if (!eqlCI(origs.items[i], "border-box")) {
                    if (layer.len > 0) layer.appendByte(' ')?;
                    layer.appendSlice(origs.items[i])?;
                }
            } else {
                if (layer.len > 0) layer.appendByte(' ')?;
                if (eqlCI(origs.items[i], "border-box") && eqlCI(clips.items[i], "no-clip")) {
                    layer.appendSlice("no-clip")?;
                } else {
                    layer.appendSlice(origs.items[i])?;
                    layer.appendByte(' ')?;
                    layer.appendSlice(clips.items[i])?;
                }
            }
            if (!eqlCI(comps.items[i], "add")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(comps.items[i])?;
            }
            if (!eqlCI(modes.items[i], "match-source")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(modes.items[i])?;
            }
            out.appendSlice(if (layer.len > 0) layer.asSlice() else "none")?;
        }
        return out;
    }

    // text-decoration
    if (eqlCI(p, "text-decoration")) {
        let out = OwnedBytes.init(alloc);
        const line = vals.items[0];
        const st = vals.items[1];
        const th = vals.items[2];
        const col = vals.items[3];
        if (!eqlCI(line, "none")) out.appendSlice(line)?;
        if (!eqlCI(st, "solid")) {
            if (out.len > 0) out.appendByte(' ')?;
            out.appendSlice(st)?;
        }
        if (!eqlCI(th, "auto")) {
            if (out.len > 0) out.appendByte(' ')?;
            out.appendSlice(th)?;
        }
        if (!eqlCI(col, "currentcolor")) {
            if (out.len > 0) out.appendByte(' ')?;
            out.appendSlice(col)?;
        }
        if (out.len == 0) out.appendSlice("none")?;
        return out;
    }

    // list-style
    if (eqlCI(p, "list-style")) {
        let out = OwnedBytes.init(alloc);
        if (!eqlCI(vals.items[0], "outside")) out.appendSlice(vals.items[0])?;
        if (!eqlCI(vals.items[1], "none")) {
            if (out.len > 0) out.appendByte(' ')?;
            out.appendSlice(vals.items[1])?;
        }
        if (!eqlCI(vals.items[2], "disc")) {
            if (out.len > 0) out.appendByte(' ')?;
            out.appendSlice(vals.items[2])?;
        }
        if (out.len == 0) out.appendSlice("outside")?;
        return out;
    }

    // columns
    if (eqlCI(p, "columns")) {
        const cw = vals.items[0];
        const cc = vals.items[1];
        if (eqlCI(cw, "auto") && eqlCI(cc, "auto")) return OwnedBytes.fromSlice(alloc, "auto")?;
        if (eqlCI(cw, "auto")) return OwnedBytes.fromSlice(alloc, cc)?;
        if (eqlCI(cc, "auto")) return OwnedBytes.fromSlice(alloc, cw)?;
        let out = OwnedBytes.init(alloc);
        out.appendSlice(cw)?;
        out.appendByte(' ')?;
        out.appendSlice(cc)?;
        return out;
    }

    // animation
    if (eqlCI(p, "animation")) {
        let durs = splitTopLevelDelim(alloc, vals.items[0], ',')?;
        let tfs = splitTopLevelDelim(alloc, vals.items[1], ',')?;
        let dels = splitTopLevelDelim(alloc, vals.items[2], ',')?;
        let iters = splitTopLevelDelim(alloc, vals.items[3], ',')?;
        let dirs = splitTopLevelDelim(alloc, vals.items[4], ',')?;
        let fills = splitTopLevelDelim(alloc, vals.items[5], ',')?;
        let plays = splitTopLevelDelim(alloc, vals.items[6], ',')?;
        let names = splitTopLevelDelim(alloc, vals.items[7], ',')?;
        const n = durs.len;
        if (n == 0 || tfs.len != n || dels.len != n || iters.len != n ||
            dirs.len != n || fills.len != n || plays.len != n || names.len != n) {
            return null;
        }
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            let layer = OwnedBytes.init(alloc);
            const du = durs.items[i];
            const tf = tfs.items[i];
            const dl = dels.items[i];
            const it = iters.items[i];
            const dr = dirs.items[i];
            const fl = fills.items[i];
            const pl = plays.items[i];
            const nm = names.items[i];
            if ((!eqlCI(du, "0s") && !eqlCI(du, "auto")) || !eqlCI(dl, "0s")) {
                layer.appendSlice(if (eqlCI(du, "auto")) "0s" else du)?;
            }
            if (!eqlCI(tf, "ease")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(tf)?;
            }
            if (!eqlCI(dl, "0s")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(dl)?;
            }
            if (!std.mem.eql(u8, it, "1")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(it)?;
            }
            if (!eqlCI(dr, "normal")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(dr)?;
            }
            if (!eqlCI(fl, "none")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(fl)?;
            }
            if (!eqlCI(pl, "running")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(pl)?;
            }
            if (!eqlCI(nm, "none")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(nm)?;
            }
            out.appendSlice(if (layer.len > 0) layer.asSlice() else "none")?;
        }
        return out;
    }

    // transition
    if (is_transition) {
        const beh_str = lookupLonghand(longhands, "transition-behavior") ?? "normal";
        if (hasImportantMarker(beh_str) || hasVarFunc(beh_str) || isCssWideKw(beh_str)) return null;
        let ps = splitTopLevelDelim(alloc, vals.items[0], ',')?;
        let ds = splitTopLevelDelim(alloc, vals.items[1], ',')?;
        let ts = splitTopLevelDelim(alloc, vals.items[2], ',')?;
        let ls = splitTopLevelDelim(alloc, vals.items[3], ',')?;
        let bs = splitTopLevelDelim(alloc, beh_str, ',')?;
        const n = ps.len;
        if (n == 0 || ds.len != n || ts.len != n || ls.len != n) return null;
        const has_matching_beh = (bs.len == n);
        if (!has_matching_beh && !(bs.len == 1 && eqlCI(bs.items[0], "normal"))) return null;
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            let layer = OwnedBytes.init(alloc);
            const pr = ps.items[i];
            const du = ds.items[i];
            const tf = ts.items[i];
            const dl = ls.items[i];
            const bh = if (has_matching_beh) bs.items[i] else "normal";
            if (!eqlCI(pr, "all")) layer.appendSlice(pr)?;
            if (!eqlCI(du, "0s") || !eqlCI(dl, "0s")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(du)?;
            }
            if (!eqlCI(tf, "ease")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(tf)?;
            }
            if (!eqlCI(dl, "0s")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(dl)?;
            }
            if (!eqlCI(bh, "normal")) {
                if (layer.len > 0) layer.appendByte(' ')?;
                layer.appendSlice(bh)?;
            }
            out.appendSlice(if (layer.len > 0) layer.asSlice() else "all")?;
        }
        return out;
    }

    // container
    if (eqlCI(p, "container")) {
        if (eqlCI(vals.items[1], "normal")) return OwnedBytes.fromSlice(alloc, vals.items[0])?;
        let out = OwnedBytes.init(alloc);
        out.appendSlice(vals.items[0])?;
        out.appendSlice(" / ")?;
        out.appendSlice(vals.items[1])?;
        return out;
    }

    return joinOwnedParts(alloc, vals.items, " ")?;
}
