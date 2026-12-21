// All 50+ CSS Property Descriptors & Parsers (port of css/property-descriptors/*.ts)
const std = @import("std");
import { CSSValue, isIdentToken, isIdentWithValue, isNumberToken, isDimensionToken, isStringToken, isFunctionValue, nonWhiteSpace, parseFunctionArgs, freeFunctionArgs } from "./syntax/parser.cp";
import { TokenType, asciiEqualsIgnoreCase } from "./syntax/tokenizer.cp";
import { Color, COLOR_BLACK, COLOR_TRANSPARENT, parseColorValue, isColorValue } from "./types/color.cp";
import { LengthPercentage, LengthPercentageTuple, ZERO_LENGTH, FIFTY_PERCENT, HUNDRED_PERCENT, isLength, isLengthPercentage, parseLengthPercentage, parseLengthPercentageTuple } from "./types/length.cp";
import { CSSImageValue, parseImage } from "./types/image.cp";
import { ListStyleType } from "./types/counter.cp";
import { parseTime } from "./types/time.cp";

// --- background-clip ---
pub enum BackgroundClip {
    BorderBox,
    PaddingBox,
    ContentBox,
}

pub fn parseBackgroundClip(alloc: std.mem.Allocator, tokens: []const CSSValue): !std.ArrayListUnmanaged(BackgroundClip) {
    let out = std.ArrayListUnmanaged(BackgroundClip).empty;
    errdefer out.deinit(alloc);
    for (tok of tokens) {
        if (!isIdentToken(tok)) continue;
        if (asciiEqualsIgnoreCase(tok.token.value, "padding-box")) {
            try out.append(alloc, BackgroundClip.PaddingBox);
        } else if (asciiEqualsIgnoreCase(tok.token.value, "content-box")) {
            try out.append(alloc, BackgroundClip.ContentBox);
        } else {
            try out.append(alloc, BackgroundClip.BorderBox);
        }
    }
    if (out.items.len == 0) {
        try out.append(alloc, BackgroundClip.BorderBox);
    }
    return out;
}

// --- background-origin ---
pub enum BackgroundOrigin {
    BorderBox,
    PaddingBox,
    ContentBox,
}

pub fn parseBackgroundOrigin(alloc: std.mem.Allocator, tokens: []const CSSValue): !std.ArrayListUnmanaged(BackgroundOrigin) {
    let out = std.ArrayListUnmanaged(BackgroundOrigin).empty;
    errdefer out.deinit(alloc);
    for (tok of tokens) {
        if (!isIdentToken(tok)) continue;
        if (asciiEqualsIgnoreCase(tok.token.value, "border-box")) {
            try out.append(alloc, BackgroundOrigin.BorderBox);
        } else if (asciiEqualsIgnoreCase(tok.token.value, "content-box")) {
            try out.append(alloc, BackgroundOrigin.ContentBox);
        } else {
            try out.append(alloc, BackgroundOrigin.PaddingBox);
        }
    }
    if (out.items.len == 0) {
        try out.append(alloc, BackgroundOrigin.PaddingBox);
    }
    return out;
}

// --- background-repeat ---
pub enum BackgroundRepeat {
    Repeat,
    NoRepeat,
    RepeatX,
    RepeatY,
}

pub fn parseBackgroundRepeat(alloc: std.mem.Allocator, tokens: []const CSSValue): !std.ArrayListUnmanaged(BackgroundRepeat) {
    let args = try parseFunctionArgs(alloc, tokens);
    defer freeFunctionArgs(alloc, &args);
    let out = std.ArrayListUnmanaged(BackgroundRepeat).empty;
    errdefer out.deinit(alloc);

    for (arg of args.items) {
        if (arg.items.items.len == 0) continue;
        const first = arg.items.items[0];
        if (arg.items.items.len == 1) {
            if (isIdentWithValue(first, "no-repeat")) {
                try out.append(alloc, BackgroundRepeat.NoRepeat);
            } else if (isIdentWithValue(first, "repeat-x")) {
                try out.append(alloc, BackgroundRepeat.RepeatX);
            } else if (isIdentWithValue(first, "repeat-y")) {
                try out.append(alloc, BackgroundRepeat.RepeatY);
            } else {
                try out.append(alloc, BackgroundRepeat.Repeat);
            }
        } else {
            const second = arg.items.items[1];
            const rx = isIdentWithValue(first, "repeat");
            const ry = isIdentWithValue(second, "repeat");
            if (rx && ry) try out.append(alloc, BackgroundRepeat.Repeat)
            else if (rx) try out.append(alloc, BackgroundRepeat.RepeatX)
            else if (ry) try out.append(alloc, BackgroundRepeat.RepeatY)
            else try out.append(alloc, BackgroundRepeat.NoRepeat);
        }
    }
    if (out.items.len == 0) {
        try out.append(alloc, BackgroundRepeat.Repeat);
    }
    return out;
}

// --- background-position ---
pub fn parseBackgroundPosition(alloc: std.mem.Allocator, tokens: []const CSSValue): !std.ArrayListUnmanaged(LengthPercentageTuple) {
    let args = try parseFunctionArgs(alloc, tokens);
    defer freeFunctionArgs(alloc, &args);
    let out = std.ArrayListUnmanaged(LengthPercentageTuple).empty;
    errdefer out.deinit(alloc);

    for (arg of args.items) {
        if (arg.items.items.len == 0) continue;
        let first = ZERO_LENGTH;
        let second = FIFTY_PERCENT;
        if (arg.items.items.len >= 1) {
            first = parseBgPosToken(arg.items.items[0]);
        }
        if (arg.items.items.len >= 2) {
            second = parseBgPosToken(arg.items.items[1]);
        }
        try out.append(alloc, LengthPercentageTuple { first: first, second: second });
    }
    if (out.items.len == 0) {
        try out.append(alloc, LengthPercentageTuple { first: ZERO_LENGTH, second: ZERO_LENGTH });
    }
    return out;
}

fn parseBgPosToken(tok: CSSValue): LengthPercentage {
    if (isIdentWithValue(tok, "left") || isIdentWithValue(tok, "top")) return ZERO_LENGTH;
    if (isIdentWithValue(tok, "center")) return FIFTY_PERCENT;
    if (isIdentWithValue(tok, "right") || isIdentWithValue(tok, "bottom")) return HUNDRED_PERCENT;
    if (isLengthPercentage(tok)) return parseLengthPercentage(tok);
    return ZERO_LENGTH;
}

// --- background-size ---
pub enum BackgroundSizeKind {
    Auto,
    Contain,
    Cover,
    Length,
}

pub struct BackgroundSizeInfo {
    pub kind: BackgroundSizeKind,
    pub width: LengthPercentage = ZERO_LENGTH,
    pub height: LengthPercentage = ZERO_LENGTH,
    pub has_height: bool = false,
}

pub fn parseBackgroundSize(alloc: std.mem.Allocator, tokens: []const CSSValue): !std.ArrayListUnmanaged(BackgroundSizeInfo) {
    let args = try parseFunctionArgs(alloc, tokens);
    defer freeFunctionArgs(alloc, &args);
    let out = std.ArrayListUnmanaged(BackgroundSizeInfo).empty;
    errdefer out.deinit(alloc);

    for (arg of args.items) {
        if (arg.items.items.len == 0) continue;
        const t0 = arg.items.items[0];
        if (isIdentWithValue(t0, "contain")) {
            try out.append(alloc, BackgroundSizeInfo { kind: BackgroundSizeKind.Contain });
        } else if (isIdentWithValue(t0, "cover")) {
            try out.append(alloc, BackgroundSizeInfo { kind: BackgroundSizeKind.Cover });
        } else if (isIdentWithValue(t0, "auto") && arg.items.items.len == 1) {
            try out.append(alloc, BackgroundSizeInfo { kind: BackgroundSizeKind.Auto });
        } else {
            let info = BackgroundSizeInfo { kind: BackgroundSizeKind.Length };
            if (isLengthPercentage(t0)) {
                info.width = parseLengthPercentage(t0);
            }
            if (arg.items.items.len >= 2 && isLengthPercentage(arg.items.items[1])) {
                info.height = parseLengthPercentage(arg.items.items[1]);
                info.has_height = true;
            }
            try out.append(alloc, info);
        }
    }
    if (out.items.len == 0) {
        try out.append(alloc, BackgroundSizeInfo { kind: BackgroundSizeKind.Auto });
    }
    return out;
}

// --- background-image ---
pub fn parseBackgroundImage(alloc: std.mem.Allocator, tokens: []const CSSValue): !std.ArrayListUnmanaged(CSSImageValue) {
    let args = try parseFunctionArgs(alloc, tokens);
    defer freeFunctionArgs(alloc, &args);
    let out = std.ArrayListUnmanaged(CSSImageValue).empty;
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) {
            out.items[i].deinit(alloc);
            i += 1;
        }
        out.deinit(alloc);
    }
    for (arg of args.items) {
        if (arg.items.items.len == 0) continue;
        const tok = arg.items.items[0];
        if (isIdentWithValue(tok, "none")) continue;
        const img = try parseImage(alloc, tok);
        if (img.kind != .None) {
            try out.append(alloc, img);
        }
    }
    return out;
}

// --- border-style ---
pub enum BorderStyle {
    None,
    Solid,
    Dashed,
    Dotted,
    Double,
    Groove,
    Ridge,
    Inset,
    Outset,
}

pub fn parseBorderStyle(val: CSSValue): BorderStyle {
    if (!isIdentToken(val)) return BorderStyle.None;
    const s = val.token.value;
    if (asciiEqualsIgnoreCase(s, "solid")) return BorderStyle.Solid;
    if (asciiEqualsIgnoreCase(s, "dashed")) return BorderStyle.Dashed;
    if (asciiEqualsIgnoreCase(s, "dotted")) return BorderStyle.Dotted;
    if (asciiEqualsIgnoreCase(s, "double")) return BorderStyle.Double;
    if (asciiEqualsIgnoreCase(s, "groove")) return BorderStyle.Groove;
    if (asciiEqualsIgnoreCase(s, "ridge")) return BorderStyle.Ridge;
    if (asciiEqualsIgnoreCase(s, "inset")) return BorderStyle.Inset;
    if (asciiEqualsIgnoreCase(s, "outset")) return BorderStyle.Outset;
    return BorderStyle.None;
}

// --- border-width ---
pub fn parseBorderWidth(val: CSSValue): f64 {
    if (isDimensionToken(val) || isNumberToken(val)) {
        return val.token.number;
    }
    if (isIdentToken(val)) {
        if (asciiEqualsIgnoreCase(val.token.value, "thin")) return 1.0;
        if (asciiEqualsIgnoreCase(val.token.value, "medium")) return 3.0;
        if (asciiEqualsIgnoreCase(val.token.value, "thick")) return 5.0;
    }
    return 0.0;
}

// --- box-shadow ---
pub struct BoxShadowItem {
    pub inset: bool = false,
    pub color: Color = COLOR_BLACK,
    pub offset_x: LengthPercentage = ZERO_LENGTH,
    pub offset_y: LengthPercentage = ZERO_LENGTH,
    pub blur: LengthPercentage = ZERO_LENGTH,
    pub spread: LengthPercentage = ZERO_LENGTH,
}

pub fn parseBoxShadow(alloc: std.mem.Allocator, tokens: []const CSSValue): !std.ArrayListUnmanaged(BoxShadowItem) {
    let out = std.ArrayListUnmanaged(BoxShadowItem).empty;
    errdefer out.deinit(alloc);
    if (tokens.len == 1 && isIdentWithValue(tokens[0], "none")) {
        return out;
    }
    let args = try parseFunctionArgs(alloc, tokens);
    defer freeFunctionArgs(alloc, &args);

    for (arg of args.items) {
        if (arg.items.items.len == 0) continue;
        let item = BoxShadowItem {};
        let len_idx: usize = 0;
        for (tok of arg.items.items) {
            if (isIdentWithValue(tok, "inset")) {
                item.inset = true;
            } else if (isLength(tok)) {
                const lp = parseLengthPercentage(tok);
                if (len_idx == 0) item.offset_x = lp
                else if (len_idx == 1) item.offset_y = lp
                else if (len_idx == 2) item.blur = lp
                else if (len_idx == 3) item.spread = lp;
                len_idx += 1;
            } else if (isColorValue(tok)) {
                item.color = parseColorValue(tok);
            }
        }
        if (len_idx >= 2) {
            try out.append(alloc, item);
        }
    }
    return out;
}

// --- direction ---
pub enum Direction {
    Ltr,
    Rtl,
}

pub fn parseDirection(val: CSSValue): Direction {
    if (isIdentWithValue(val, "rtl")) return Direction.Rtl;
    return Direction.Ltr;
}

// --- display (bitmask matching upstream) ---
pub const DISPLAY_NONE: u32 = 0;
pub const DISPLAY_BLOCK: u32 = 1 << 1;
pub const DISPLAY_INLINE: u32 = 1 << 2;
pub const DISPLAY_RUN_IN: u32 = 1 << 3;
pub const DISPLAY_FLOW: u32 = 1 << 4;
pub const DISPLAY_FLOW_ROOT: u32 = 1 << 5;
pub const DISPLAY_TABLE: u32 = 1 << 6;
pub const DISPLAY_FLEX: u32 = 1 << 7;
pub const DISPLAY_GRID: u32 = 1 << 8;
pub const DISPLAY_RUBY: u32 = 1 << 9;
pub const DISPLAY_SUBGRID: u32 = 1 << 10;
pub const DISPLAY_LIST_ITEM: u32 = 1 << 11;
pub const DISPLAY_TABLE_ROW_GROUP: u32 = 1 << 12;
pub const DISPLAY_TABLE_HEADER_GROUP: u32 = 1 << 13;
pub const DISPLAY_TABLE_FOOTER_GROUP: u32 = 1 << 14;
pub const DISPLAY_TABLE_ROW: u32 = 1 << 15;
pub const DISPLAY_TABLE_CELL: u32 = 1 << 16;
pub const DISPLAY_TABLE_COLUMN_GROUP: u32 = 1 << 17;
pub const DISPLAY_TABLE_COLUMN: u32 = 1 << 18;
pub const DISPLAY_TABLE_CAPTION: u32 = 1 << 19;
pub const DISPLAY_RUBY_BASE: u32 = 1 << 20;
pub const DISPLAY_RUBY_TEXT: u32 = 1 << 21;
pub const DISPLAY_RUBY_BASE_CONTAINER: u32 = 1 << 22;
pub const DISPLAY_RUBY_TEXT_CONTAINER: u32 = 1 << 23;
pub const DISPLAY_CONTENTS: u32 = 1 << 24;
pub const DISPLAY_INLINE_BLOCK: u32 = 1 << 25;
pub const DISPLAY_INLINE_LIST_ITEM: u32 = 1 << 26;
pub const DISPLAY_INLINE_TABLE: u32 = 1 << 27;
pub const DISPLAY_INLINE_FLEX: u32 = 1 << 28;
pub const DISPLAY_INLINE_GRID: u32 = 1 << 29;

pub fn parseDisplayValue(name: []const u8): u32 {
    if (asciiEqualsIgnoreCase(name, "none")) return DISPLAY_NONE;
    if (asciiEqualsIgnoreCase(name, "block")) return DISPLAY_BLOCK;
    if (asciiEqualsIgnoreCase(name, "inline")) return DISPLAY_INLINE;
    if (asciiEqualsIgnoreCase(name, "run-in")) return DISPLAY_RUN_IN;
    if (asciiEqualsIgnoreCase(name, "flow")) return DISPLAY_FLOW;
    if (asciiEqualsIgnoreCase(name, "flow-root")) return DISPLAY_FLOW_ROOT;
    if (asciiEqualsIgnoreCase(name, "table")) return DISPLAY_TABLE;
    if (asciiEqualsIgnoreCase(name, "flex") || asciiEqualsIgnoreCase(name, "-webkit-box")) return DISPLAY_FLEX;
    if (asciiEqualsIgnoreCase(name, "grid")) return DISPLAY_GRID;
    if (asciiEqualsIgnoreCase(name, "ruby")) return DISPLAY_RUBY;
    if (asciiEqualsIgnoreCase(name, "subgrid")) return DISPLAY_SUBGRID;
    if (asciiEqualsIgnoreCase(name, "list-item")) return DISPLAY_LIST_ITEM;
    if (asciiEqualsIgnoreCase(name, "table-row-group")) return DISPLAY_TABLE_ROW_GROUP;
    if (asciiEqualsIgnoreCase(name, "table-header-group")) return DISPLAY_TABLE_HEADER_GROUP;
    if (asciiEqualsIgnoreCase(name, "table-footer-group")) return DISPLAY_TABLE_FOOTER_GROUP;
    if (asciiEqualsIgnoreCase(name, "table-row")) return DISPLAY_TABLE_ROW;
    if (asciiEqualsIgnoreCase(name, "table-cell")) return DISPLAY_TABLE_CELL;
    if (asciiEqualsIgnoreCase(name, "table-column-group")) return DISPLAY_TABLE_COLUMN_GROUP;
    if (asciiEqualsIgnoreCase(name, "table-column")) return DISPLAY_TABLE_COLUMN;
    if (asciiEqualsIgnoreCase(name, "table-caption")) return DISPLAY_TABLE_CAPTION;
    if (asciiEqualsIgnoreCase(name, "ruby-base")) return DISPLAY_RUBY_BASE;
    if (asciiEqualsIgnoreCase(name, "ruby-text")) return DISPLAY_RUBY_TEXT;
    if (asciiEqualsIgnoreCase(name, "ruby-base-container")) return DISPLAY_RUBY_BASE_CONTAINER;
    if (asciiEqualsIgnoreCase(name, "ruby-text-container")) return DISPLAY_RUBY_TEXT_CONTAINER;
    if (asciiEqualsIgnoreCase(name, "contents")) return DISPLAY_CONTENTS;
    if (asciiEqualsIgnoreCase(name, "inline-block")) return DISPLAY_INLINE_BLOCK;
    if (asciiEqualsIgnoreCase(name, "inline-list-item")) return DISPLAY_INLINE_LIST_ITEM;
    if (asciiEqualsIgnoreCase(name, "inline-table")) return DISPLAY_INLINE_TABLE;
    if (asciiEqualsIgnoreCase(name, "inline-flex")) return DISPLAY_INLINE_FLEX;
    if (asciiEqualsIgnoreCase(name, "inline-grid")) return DISPLAY_INLINE_GRID;
    return DISPLAY_INLINE_BLOCK;
}

pub fn parseDisplay(tokens: []const CSSValue): u32 {
    let bitmask: u32 = 0;
    let found = false;
    for (tok of tokens) {
        if (isIdentToken(tok)) {
            const v = parseDisplayValue(tok.token.value);
            if (v == DISPLAY_NONE) return DISPLAY_NONE;
            bitmask |= v;
            found = true;
        }
    }
    return if (found) bitmask else DISPLAY_INLINE_BLOCK;
}

// --- float ---
pub enum Float {
    None,
    Left,
    Right,
    InlineStart,
    InlineEnd,
}

pub fn parseFloat(val: CSSValue): Float {
    if (!isIdentToken(val)) return Float.None;
    if (asciiEqualsIgnoreCase(val.token.value, "left")) return Float.Left;
    if (asciiEqualsIgnoreCase(val.token.value, "right")) return Float.Right;
    if (asciiEqualsIgnoreCase(val.token.value, "inline-start")) return Float.InlineStart;
    if (asciiEqualsIgnoreCase(val.token.value, "inline-end")) return Float.InlineEnd;
    return Float.None;
}

// --- font-* ---
pub enum FontStyle {
    Normal,
    Italic,
    Oblique,
}

pub fn parseFontStyle(val: CSSValue): FontStyle {
    if (isIdentWithValue(val, "italic")) return FontStyle.Italic;
    if (isIdentWithValue(val, "oblique")) return FontStyle.Oblique;
    return FontStyle.Normal;
}

pub fn parseFontWeight(val: CSSValue): u32 {
    if (isNumberToken(val)) {
        const n = val.token.number;
        if (n < 100.0) return 100;
        if (n > 900.0) return 900;
        return n as u32;
    }
    if (isIdentToken(val)) {
        if (asciiEqualsIgnoreCase(val.token.value, "bold")) return 700;
        if (asciiEqualsIgnoreCase(val.token.value, "bolder")) return 700;
        if (asciiEqualsIgnoreCase(val.token.value, "lighter")) return 300;
    }
    return 400;
}

pub fn parseFontFamily(alloc: std.mem.Allocator, tokens: []const CSSValue): !std.ArrayListUnmanaged([]const u8) {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer {
        for (s of out.items) unsafe { alloc.free(s); }
        out.deinit(alloc);
    }
    let acc = std.ArrayListUnmanaged(u8).empty;
    defer acc.deinit(alloc);

    for (tok of tokens) {
        if (tok.tokenType() == TokenType.CommaToken) {
            if (acc.items.len > 0) {
                try out.append(alloc, try unsafe { alloc.dupe(u8, std.mem.trim(u8, acc.items, " \t")) });
                acc.clearRetainingCapacity();
            }
        } else if (isStringToken(tok)) {
            if (acc.items.len > 0) try acc.append(alloc, ' ');
            try acc.appendSlice(alloc, tok.token.value);
        } else if (isIdentToken(tok)) {
            if (acc.items.len > 0) try acc.append(alloc, ' ');
            try acc.appendSlice(alloc, tok.token.value);
        }
    }
    if (acc.items.len > 0) {
        try out.append(alloc, try unsafe { alloc.dupe(u8, std.mem.trim(u8, acc.items, " \t")) });
    }
    if (out.items.len == 0) {
        try out.append(alloc, try unsafe { alloc.dupe(u8, "sans-serif") });
    }
    return out;
}

// --- letter-spacing & line-height & line-break ---
pub fn parseLetterSpacing(val: CSSValue): f64 {
    if (isIdentWithValue(val, "normal")) return 0.0;
    if (isDimensionToken(val) || isNumberToken(val)) return val.token.number;
    return 0.0;
}

pub enum LineBreak {
    Normal,
    Strict,
}

pub fn parseLineBreak(val: CSSValue): LineBreak {
    if (isIdentWithValue(val, "strict")) return LineBreak.Strict;
    return LineBreak.Normal;
}

pub fn parseLineHeight(val: CSSValue, font_size: f64): f64 {
    if (isIdentWithValue(val, "normal")) return font_size * 1.2;
    if (isNumberToken(val)) return val.token.number * font_size;
    if (isLengthPercentage(val)) {
        const lp = parseLengthPercentage(val);
        if (lp.isPercentage()) return (lp.number / 100.0) * font_size;
        return lp.number;
    }
    return font_size * 1.2;
}

// --- list-style-* ---
pub enum ListStylePosition {
    Inside,
    Outside,
}

pub fn parseListStylePosition(val: CSSValue): ListStylePosition {
    if (isIdentWithValue(val, "inside")) return ListStylePosition.Inside;
    return ListStylePosition.Outside;
}

pub fn parseListStyleType(val: CSSValue): ListStyleType {
    if (!isIdentToken(val)) return ListStyleType.Disc;
    const s = val.token.value;
    if (asciiEqualsIgnoreCase(s, "none")) return ListStyleType.None;
    if (asciiEqualsIgnoreCase(s, "disc")) return ListStyleType.Disc;
    if (asciiEqualsIgnoreCase(s, "circle")) return ListStyleType.Circle;
    if (asciiEqualsIgnoreCase(s, "square")) return ListStyleType.Square;
    if (asciiEqualsIgnoreCase(s, "decimal")) return ListStyleType.Decimal;
    if (asciiEqualsIgnoreCase(s, "cjk-decimal")) return ListStyleType.CjkDecimal;
    if (asciiEqualsIgnoreCase(s, "decimal-leading-zero")) return ListStyleType.DecimalLeadingZero;
    if (asciiEqualsIgnoreCase(s, "lower-roman")) return ListStyleType.LowerRoman;
    if (asciiEqualsIgnoreCase(s, "upper-roman")) return ListStyleType.UpperRoman;
    if (asciiEqualsIgnoreCase(s, "lower-greek")) return ListStyleType.LowerGreek;
    if (asciiEqualsIgnoreCase(s, "lower-alpha") || asciiEqualsIgnoreCase(s, "lower-latin")) return ListStyleType.LowerAlpha;
    if (asciiEqualsIgnoreCase(s, "upper-alpha") || asciiEqualsIgnoreCase(s, "upper-latin")) return ListStyleType.UpperAlpha;
    if (asciiEqualsIgnoreCase(s, "arabic-indic")) return ListStyleType.ArabicIndic;
    if (asciiEqualsIgnoreCase(s, "armenian")) return ListStyleType.Armenian;
    if (asciiEqualsIgnoreCase(s, "bengali")) return ListStyleType.Bengali;
    if (asciiEqualsIgnoreCase(s, "cambodian")) return ListStyleType.Cambodian;
    if (asciiEqualsIgnoreCase(s, "cjk-earthly-branch")) return ListStyleType.CjkEarthlyBranch;
    if (asciiEqualsIgnoreCase(s, "cjk-heavenly-stem")) return ListStyleType.CjkHeavenlyStem;
    if (asciiEqualsIgnoreCase(s, "cjk-ideographic")) return ListStyleType.CjkIdeographic;
    if (asciiEqualsIgnoreCase(s, "devanagari")) return ListStyleType.Devanagari;
    if (asciiEqualsIgnoreCase(s, "georgian")) return ListStyleType.Georgian;
    if (asciiEqualsIgnoreCase(s, "gujarati")) return ListStyleType.Gujarati;
    if (asciiEqualsIgnoreCase(s, "gurmukhi")) return ListStyleType.Gurmukhi;
    if (asciiEqualsIgnoreCase(s, "hebrew")) return ListStyleType.Hebrew;
    if (asciiEqualsIgnoreCase(s, "hiragana")) return ListStyleType.Hiragana;
    if (asciiEqualsIgnoreCase(s, "katakana")) return ListStyleType.Katakana;
    if (asciiEqualsIgnoreCase(s, "kannada")) return ListStyleType.Kannada;
    if (asciiEqualsIgnoreCase(s, "khmer")) return ListStyleType.Khmer;
    if (asciiEqualsIgnoreCase(s, "lao")) return ListStyleType.Lao;
    if (asciiEqualsIgnoreCase(s, "malayalam")) return ListStyleType.Malayalam;
    if (asciiEqualsIgnoreCase(s, "mongolian")) return ListStyleType.Mongolian;
    if (asciiEqualsIgnoreCase(s, "myanmar")) return ListStyleType.Myanmar;
    if (asciiEqualsIgnoreCase(s, "oriya")) return ListStyleType.Oriya;
    if (asciiEqualsIgnoreCase(s, "persian")) return ListStyleType.Persian;
    if (asciiEqualsIgnoreCase(s, "tamil")) return ListStyleType.Tamil;
    if (asciiEqualsIgnoreCase(s, "telugu")) return ListStyleType.Telugu;
    if (asciiEqualsIgnoreCase(s, "thai")) return ListStyleType.Thai;
    if (asciiEqualsIgnoreCase(s, "tibetan")) return ListStyleType.Tibetan;
    if (asciiEqualsIgnoreCase(s, "disclosure-open")) return ListStyleType.DisclosureOpen;
    if (asciiEqualsIgnoreCase(s, "disclosure-closed")) return ListStyleType.DisclosureClosed;
    return ListStyleType.Disc;
}

// --- opacity ---
pub fn parseOpacity(val: CSSValue): f64 {
    if (isNumberToken(val)) {
        let v = val.token.number;
        if (v < 0.0) v = 0.0;
        if (v > 1.0) v = 1.0;
        return v;
    }
    return 1.0;
}

// --- overflow & overflow-wrap ---
pub enum Overflow {
    Visible,
    Hidden,
    Scroll,
    Clip,
    Auto,
}

fn parseOverflowIdent(val: CSSValue): Overflow {
    if (isIdentWithValue(val, "hidden")) return Overflow.Hidden;
    if (isIdentWithValue(val, "scroll")) return Overflow.Scroll;
    if (isIdentWithValue(val, "clip")) return Overflow.Clip;
    if (isIdentWithValue(val, "auto")) return Overflow.Auto;
    return Overflow.Visible;
}

pub fn parseOverflow(tokens: []const CSSValue): [2]Overflow {
    let ox = Overflow.Visible;
    let oy = Overflow.Visible;
    let count: usize = 0;
    for (tok of tokens) {
        if (isIdentToken(tok)) {
            if (count == 0) {
                ox = parseOverflowIdent(tok);
                oy = ox;
            } else if (count == 1) {
                oy = parseOverflowIdent(tok);
            }
            count += 1;
        }
    }
    return [ox, oy];
}

pub enum OverflowWrap {
    Normal,
    BreakWord,
}

pub fn parseOverflowWrap(val: CSSValue): OverflowWrap {
    if (isIdentWithValue(val, "break-word") || isIdentWithValue(val, "anywhere")) {
        return OverflowWrap.BreakWord;
    }
    return OverflowWrap.Normal;
}

// --- paint-order ---
pub enum PaintOrderLayer {
    Fill,
    Stroke,
    Markers,
}

pub fn parsePaintOrder(tokens: []const CSSValue): [3]PaintOrderLayer {
    let layers: [3]PaintOrderLayer = [PaintOrderLayer.Fill, PaintOrderLayer.Stroke, PaintOrderLayer.Markers];
    let idx: usize = 0;
    for (tok of tokens) {
        if (!isIdentToken(tok) || idx >= 3) continue;
        if (asciiEqualsIgnoreCase(tok.token.value, "fill")) {
            layers[idx] = PaintOrderLayer.Fill;
            idx += 1;
        } else if (asciiEqualsIgnoreCase(tok.token.value, "stroke")) {
            layers[idx] = PaintOrderLayer.Stroke;
            idx += 1;
        } else if (asciiEqualsIgnoreCase(tok.token.value, "markers")) {
            layers[idx] = PaintOrderLayer.Markers;
            idx += 1;
        }
    }
    return layers;
}

// --- position ---
pub enum Position {
    Static,
    Relative,
    Absolute,
    Fixed,
    Sticky,
}

pub fn parsePosition(val: CSSValue): Position {
    if (!isIdentToken(val)) return Position.Static;
    if (asciiEqualsIgnoreCase(val.token.value, "relative")) return Position.Relative;
    if (asciiEqualsIgnoreCase(val.token.value, "absolute")) return Position.Absolute;
    if (asciiEqualsIgnoreCase(val.token.value, "fixed")) return Position.Fixed;
    if (asciiEqualsIgnoreCase(val.token.value, "sticky")) return Position.Sticky;
    return Position.Static;
}

// --- quotes ---
pub struct QuotePair {
    pub open: []const u8,
    pub close: []const u8,
}

pub fn getQuote(pairs: []const QuotePair, depth: usize, open: bool): []const u8 {
    if (pairs.len == 0) {
        return if (open) "\"" else "\"";
    }
    const idx = if (depth < pairs.len) depth else pairs.len - 1;
    return if (open) pairs[idx].open else pairs[idx].close;
}

// --- text-align ---
pub enum TextAlign {
    Left,
    Center,
    Right,
    Justify,
}

pub fn parseTextAlign(val: CSSValue): TextAlign {
    if (!isIdentToken(val)) return TextAlign.Left;
    if (asciiEqualsIgnoreCase(val.token.value, "right") || asciiEqualsIgnoreCase(val.token.value, "end")) return TextAlign.Right;
    if (asciiEqualsIgnoreCase(val.token.value, "center")) return TextAlign.Center;
    if (asciiEqualsIgnoreCase(val.token.value, "justify")) return TextAlign.Justify;
    return TextAlign.Left;
}

// --- text-decoration-line ---
pub const TEXT_DECORATION_NONE: u32 = 0;
pub const TEXT_DECORATION_UNDERLINE: u32 = 1 << 0;
pub const TEXT_DECORATION_OVERLINE: u32 = 1 << 1;
pub const TEXT_DECORATION_LINE_THROUGH: u32 = 1 << 2;
pub const TEXT_DECORATION_BLINK: u32 = 1 << 3;

pub fn parseTextDecorationLine(tokens: []const CSSValue): u32 {
    let flags: u32 = TEXT_DECORATION_NONE;
    for (tok of tokens) {
        if (!isIdentToken(tok)) continue;
        if (asciiEqualsIgnoreCase(tok.token.value, "underline")) flags |= TEXT_DECORATION_UNDERLINE;
        else if (asciiEqualsIgnoreCase(tok.token.value, "overline")) flags |= TEXT_DECORATION_OVERLINE;
        else if (asciiEqualsIgnoreCase(tok.token.value, "line-through")) flags |= TEXT_DECORATION_LINE_THROUGH;
        else if (asciiEqualsIgnoreCase(tok.token.value, "blink")) flags |= TEXT_DECORATION_BLINK;
    }
    return flags;
}

// --- text-shadow ---
pub struct TextShadowItem {
    pub color: Color = COLOR_TRANSPARENT,
    pub offset_x: LengthPercentage = ZERO_LENGTH,
    pub offset_y: LengthPercentage = ZERO_LENGTH,
    pub blur: LengthPercentage = ZERO_LENGTH,
}

pub fn parseTextShadow(alloc: std.mem.Allocator, tokens: []const CSSValue): !std.ArrayListUnmanaged(TextShadowItem) {
    let out = std.ArrayListUnmanaged(TextShadowItem).empty;
    errdefer out.deinit(alloc);
    if (tokens.len == 1 && isIdentWithValue(tokens[0], "none")) {
        return out;
    }
    let args = try parseFunctionArgs(alloc, tokens);
    defer freeFunctionArgs(alloc, &args);

    for (arg of args.items) {
        if (arg.items.items.len == 0) continue;
        let item = TextShadowItem {};
        let len_idx: usize = 0;
        for (tok of arg.items.items) {
            if (isLength(tok)) {
                const lp = parseLengthPercentage(tok);
                if (len_idx == 0) item.offset_x = lp
                else if (len_idx == 1) item.offset_y = lp
                else if (len_idx == 2) item.blur = lp;
                len_idx += 1;
            } else if (isColorValue(tok)) {
                item.color = parseColorValue(tok);
            }
        }
        if (len_idx >= 2) {
            try out.append(alloc, item);
        }
    }
    return out;
}

// --- text-transform ---
pub enum TextTransform {
    None,
    Uppercase,
    Lowercase,
    Capitalize,
}

pub fn parseTextTransform(val: CSSValue): TextTransform {
    if (!isIdentToken(val)) return TextTransform.None;
    if (asciiEqualsIgnoreCase(val.token.value, "uppercase")) return TextTransform.Uppercase;
    if (asciiEqualsIgnoreCase(val.token.value, "lowercase")) return TextTransform.Lowercase;
    if (asciiEqualsIgnoreCase(val.token.value, "capitalize")) return TextTransform.Capitalize;
    return TextTransform.None;
}

// --- transform & transform-origin ---
pub struct TransformMatrix {
    pub m: [6]f64,

    pub static fn identity(): TransformMatrix {
        return TransformMatrix { m: [1.0, 0.0, 0.0, 1.0, 0.0, 0.0] };
    }

    pub fn isIdentity(): bool {
        return _.m[0] == 1.0 && _.m[1] == 0.0 && _.m[2] == 0.0 &&
            _.m[3] == 1.0 && _.m[4] == 0.0 && _.m[5] == 0.0;
    }

    pub fn applyPoint(x: f64, y: f64): [2]f64 {
        return [
            _.m[0] * x + _.m[2] * y + _.m[4],
            _.m[1] * x + _.m[3] * y + _.m[5],
        ];
    }

    pub fn multiply(other: TransformMatrix): TransformMatrix {
        return TransformMatrix {
            m: [
                _.m[0] * other.m[0] + _.m[2] * other.m[1],
                _.m[1] * other.m[0] + _.m[3] * other.m[1],
                _.m[0] * other.m[2] + _.m[2] * other.m[3],
                _.m[1] * other.m[2] + _.m[3] * other.m[3],
                _.m[0] * other.m[4] + _.m[2] * other.m[5] + _.m[4],
                _.m[1] * other.m[4] + _.m[3] * other.m[5] + _.m[5],
            ],
        };
    }
}

pub fn parseTransform(val: CSSValue): TransformMatrix? {
    if (isIdentWithValue(val, "none")) return null;
    if (!isFunctionValue(val)) return null;

    let nums: [16]f64 = [0.0; 16];
    let count: usize = 0;
    for (v of val.values.items) {
        if (isNumberToken(v) || isDimensionToken(v)) {
            if (count < 16) {
                nums[count] = v.token.number;
                count += 1;
            }
        }
    }
    if (asciiEqualsIgnoreCase(val.name, "matrix") && count >= 6) {
        return TransformMatrix { m: [nums[0], nums[1], nums[2], nums[3], nums[4], nums[5]] };
    }
    if (asciiEqualsIgnoreCase(val.name, "matrix3d") && count >= 16) {
        return TransformMatrix { m: [nums[0], nums[1], nums[4], nums[5], nums[12], nums[13]] };
    }
    if (asciiEqualsIgnoreCase(val.name, "translate") && count >= 1) {
        const ty = if (count >= 2) nums[1] else 0.0;
        return TransformMatrix { m: [1.0, 0.0, 0.0, 1.0, nums[0], ty] };
    }
    if (asciiEqualsIgnoreCase(val.name, "scale") && count >= 1) {
        const sy = if (count >= 2) nums[1] else nums[0];
        return TransformMatrix { m: [nums[0], 0.0, 0.0, sy, 0.0, 0.0] };
    }
    if (asciiEqualsIgnoreCase(val.name, "rotate") && count >= 1) {
        const rad_val = (nums[0] * 3.14159265358979323846) / 180.0;
        const c = @cos(rad_val);
        const s = @sin(rad_val);
        return TransformMatrix { m: [c, s, -s, c, 0.0, 0.0] };
    }
    return null;
}

pub fn parseTransformOrigin(tokens: []const CSSValue): LengthPercentageTuple {
    let filtered: [2]LengthPercentage = [FIFTY_PERCENT, FIFTY_PERCENT];
    let count: usize = 0;
    for (tok of tokens) {
        if (isLengthPercentage(tok) && count < 2) {
            filtered[count] = parseLengthPercentage(tok);
            count += 1;
        }
    }
    return LengthPercentageTuple { first: filtered[0], second: filtered[1] };
}

// --- visibility ---
pub enum Visibility {
    Visible,
    Hidden,
    Collapse,
}

pub fn parseVisibility(val: CSSValue): Visibility {
    if (isIdentWithValue(val, "hidden")) return Visibility.Hidden;
    if (isIdentWithValue(val, "collapse")) return Visibility.Collapse;
    return Visibility.Visible;
}

// --- word-break ---
pub enum WordBreak {
    Normal,
    BreakAll,
    KeepAll,
}

pub fn parseWordBreak(val: CSSValue): WordBreak {
    if (isIdentWithValue(val, "break-all")) return WordBreak.BreakAll;
    if (isIdentWithValue(val, "keep-all")) return WordBreak.KeepAll;
    return WordBreak.Normal;
}

// --- z-index ---
pub struct ZIndex {
    pub order: i32 = 0,
    pub auto: bool = true,
}

pub fn parseZIndex(val: CSSValue): ZIndex {
    if (isNumberToken(val)) {
        return ZIndex { order: (val.token.number) as i32, auto: false };
    }
    return ZIndex { order: 0, auto: true };
}

// --- duration ---
pub fn parseDuration(alloc: std.mem.Allocator, tokens: []const CSSValue): !std.ArrayListUnmanaged(f64) {
    let out = std.ArrayListUnmanaged(f64).empty;
    errdefer out.deinit(alloc);
    for (tok of tokens) {
        if (isDimensionToken(tok)) {
            try out.append(alloc, parseTime(tok));
        }
    }
    if (out.items.len == 0) {
        try out.append(alloc, 0.0);
    }
    return out;
}

// --- counter-increment / counter-reset ---
pub struct CounterItem {
    pub counter: []const u8,
    pub value: i32,
}

pub fn parseCounterSpec(alloc: std.mem.Allocator, tokens: []const CSSValue, default_val: i32): !std.ArrayListUnmanaged(CounterItem) {
    let out = std.ArrayListUnmanaged(CounterItem).empty;
    errdefer {
        for (c of out.items) unsafe { alloc.free(c.counter); }
        out.deinit(alloc);
    }
    let filtered = std.ArrayListUnmanaged(CSSValue).empty;
    defer filtered.deinit(alloc);
    for (t of tokens) {
        if (nonWhiteSpace(t)) try filtered.append(alloc, t);
    }
    if (filtered.items.len == 0) return out;
    if (filtered.items.len == 1 && isIdentWithValue(filtered.items[0], "none")) return out;

    let i: usize = 0;
    while (i < filtered.items.len) {
        const cur = filtered.items[i];
        if (isIdentToken(cur)) {
            let val = default_val;
            if (i + 1 < filtered.items.len && isNumberToken(filtered.items[i + 1])) {
                val = (filtered.items[i + 1].token.number) as i32;
                i += 2;
            } else {
                i += 1;
            }
            const name_copy = try unsafe { alloc.dupe(u8, cur.token.value) };
            errdefer { unsafe { alloc.free(name_copy); } }
            try out.append(alloc, CounterItem { counter: name_copy, value: val });
        } else {
            i += 1;
        }
    }
    return out;
}

// --- webkit-text-stroke-width ---
pub fn parseWebkitTextStrokeWidth(val: CSSValue): f64 {
    if (isDimensionToken(val) || isNumberToken(val)) {
        return val.token.number;
    }
    return 0.0;
}
