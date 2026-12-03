// Pure CP tree/ranged style resolution and whitespace collapsing for parley.
// 1:1 port of parley::resolve ({mod.rs, range.rs, tree.rs}) and builder.rs core logic.

import {
    FontStack,
    FontWeight,
    FontStyle,
    FontWidth,
    LineHeight,
    OverflowWrap,
    WordBreak,
    WhiteSpaceCollapse,
    TextWrapMode,
    VerticalAlign,
    TextBrush,
    TextStyle,
    InlineBox,
} from "./style.cp";

pub struct StyleRange {
    start: usize = 0;
    end: usize = 0;

    static fn new(start: usize, end: usize): StyleRange {
        return StyleRange{ start: start, end: end };
    }

    fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    fn contains(index: usize): bool {
        return index >= _.start && index < _.end;
    }

    fn clamp(max_len: usize): StyleRange {
        let s = _.start;
        let e = _.end;
        if (s > max_len) s = max_len;
        if (e > max_len) e = max_len;
        if (e < s) e = s;
        return StyleRange{ start: s, end: e };
    }

    fn eql(other: StyleRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

pub struct FontVariation {
    tag: u32 = 0;
    value: f32 = 0.0;

    static fn fromBytes(b0: u8, b1: u8, b2: u8, b3: u8, value: f32): FontVariation {
        const tag = ((b0 as u32) << 24) | ((b1 as u32) << 16) | ((b2 as u32) << 8) | (b3 as u32);
        return FontVariation{ tag: tag, value: value };
    }

    fn eql(other: FontVariation): bool {
        return _.tag == other.tag && nearlyEqF32(_.value, other.value);
    }
}

pub struct FontFeature {
    tag: u32 = 0;
    value: u16 = 0;

    static fn fromBytes(b0: u8, b1: u8, b2: u8, b3: u8, value: u16): FontFeature {
        const tag = ((b0 as u32) << 24) | ((b1 as u32) << 16) | ((b2 as u32) << 8) | (b3 as u32);
        return FontFeature{ tag: tag, value: value };
    }

    fn eql(other: FontFeature): bool {
        return _.tag == other.tag && _.value == other.value;
    }
}

pub enum LineBreak {
    Auto,
    Loose,
    Normal,
    Strict,
    Anywhere,
}

pub enum CollapsedSpace {
    Space,
    IdeographicSpace,

    fn asStr(): string {
        return switch (_) {
            .Space => " ",
            .IdeographicSpace => "\u{3000}",
        };
    }
}

pub enum TextTransform {
    None,
    Uppercase,
    Lowercase,
    Capitalize,
    FullWidth,
}

pub fn nearlyEqF32(a: f32, b: f32): bool {
    const diff = if (a > b) a - b else b - a;
    return diff <= 0.0001;
}

pub fn nearlyEqOptF32(a: f32?, b: f32?): bool {
    if (va := a) {
        if (vb := b) {
            return nearlyEqF32(va, vb);
        }
        return false;
    }
    return b == null;
}

fn eqlOptBrush(a: TextBrush?, b: TextBrush?): bool {
    if (va := a) {
        if (vb := b) {
            return va.eql(vb);
        }
        return false;
    }
    return b == null;
}

fn eqlOptString(a: string?, b: string?): bool {
    if (va := a) {
        if (vb := b) {
            return std.mem.eql(u8, va, vb);
        }
        return false;
    }
    return b == null;
}

fn eqlFontStack(a: FontStack, b: FontStack): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const eq = switch (a.families[i]) {
            .Generic => |ga| switch (b.families[i]) {
                .Generic => |gb| ga == gb,
                .Named => false,
            },
            .Named => |na| switch (b.families[i]) {
                .Named => |nb| std.mem.eql(u8, na, nb),
                .Generic => false,
            },
        };
        if (!eq) return false;
    }
    return true;
}

fn scaleLineHeight(lh: LineHeight, scale: f32): LineHeight {
    return switch (lh) {
        .FontSizeRelative => |f| LineHeight{ FontSizeRelative: f },
        .Absolute => |px| LineHeight{ Absolute: px * scale },
        .MetricsRelative => |f| LineHeight{ MetricsRelative: f },
    };
}

fn eqlLineHeight(a: LineHeight, b: LineHeight): bool {
    return switch (a) {
        .FontSizeRelative => |fa| switch (b) {
            .FontSizeRelative => |fb| nearlyEqF32(fa, fb),
            else => false,
        },
        .Absolute => |pa| switch (b) {
            .Absolute => |pb| nearlyEqF32(pa, pb),
            else => false,
        },
        .MetricsRelative => |ma| switch (b) {
            .MetricsRelative => |mb| nearlyEqF32(ma, mb),
            else => false,
        },
    };
}

fn scaleVerticalAlign(va: VerticalAlign, scale: f32): VerticalAlign {
    return switch (va) {
        .Offset => |off| VerticalAlign{ Offset: off * scale },
        else => va,
    };
}

fn eqlVerticalAlign(a: VerticalAlign, b: VerticalAlign): bool {
    return switch (a) {
        .Baseline => b == .Baseline,
        .Top => b == .Top,
        .Middle => b == .Middle,
        .Bottom => b == .Bottom,
        .TextTop => b == .TextTop,
        .TextBottom => b == .TextBottom,
        .Sub => b == .Sub,
        .Super => b == .Super,
        .Offset => |oa| switch (b) {
            .Offset => |ob| nearlyEqF32(oa, ob),
            else => false,
        },
    };
}

pub enum StyleProperty {
    FontStack: FontStack,
    FontSize: f32,
    FontWidth: FontWidth,
    FontStyle: FontStyle,
    FontWeight: FontWeight,
    FontVariationsId: usize,
    FontFeaturesId: usize,
    Locale: string?,
    Brush: TextBrush,
    Underline: bool,
    UnderlineOffset: f32?,
    UnderlineSize: f32?,
    UnderlineBrush: TextBrush?,
    Strikethrough: bool,
    StrikethroughOffset: f32?,
    StrikethroughSize: f32?,
    StrikethroughBrush: TextBrush?,
    LineHeight: LineHeight,
    VerticalAlign: VerticalAlign,
    WordSpacing: f32,
    LetterSpacing: f32,
    WordBreak: WordBreak,
    LineBreak: LineBreak,
    OverflowWrap: OverflowWrap,
    TextWrapMode: TextWrapMode,
    WhiteSpaceCollapse: WhiteSpaceCollapse,
    CollapsedSpace: CollapsedSpace,
    TextTransform: TextTransform,

    fn tagIndex(): usize {
        return switch (_) {
            .FontStack => 0,
            .FontSize => 1,
            .FontWidth => 2,
            .FontStyle => 3,
            .FontWeight => 4,
            .FontVariationsId => 5,
            .FontFeaturesId => 6,
            .Locale => 7,
            .Brush => 8,
            .Underline => 9,
            .UnderlineOffset => 10,
            .UnderlineSize => 11,
            .UnderlineBrush => 12,
            .Strikethrough => 13,
            .StrikethroughOffset => 14,
            .StrikethroughSize => 15,
            .StrikethroughBrush => 16,
            .LineHeight => 17,
            .VerticalAlign => 18,
            .WordSpacing => 19,
            .LetterSpacing => 20,
            .WordBreak => 21,
            .LineBreak => 22,
            .OverflowWrap => 23,
            .TextWrapMode => 24,
            .WhiteSpaceCollapse => 25,
            .CollapsedSpace => 26,
            .TextTransform => 27,
        };
    }

    fn scaled(scale: f32): StyleProperty {
        if (nearlyEqF32(scale, 1.0)) return _;
        return switch (_) {
            .FontSize => |v| StyleProperty{ FontSize: v * scale },
            .UnderlineOffset => |opt| blk: {
                if (v := opt) break :blk StyleProperty{ UnderlineOffset: v * scale };
                break :blk StyleProperty{ UnderlineOffset: null };
            },
            .UnderlineSize => |opt| blk: {
                if (v := opt) break :blk StyleProperty{ UnderlineSize: v * scale };
                break :blk StyleProperty{ UnderlineSize: null };
            },
            .StrikethroughOffset => |opt| blk: {
                if (v := opt) break :blk StyleProperty{ StrikethroughOffset: v * scale };
                break :blk StyleProperty{ StrikethroughOffset: null };
            },
            .StrikethroughSize => |opt| blk: {
                if (v := opt) break :blk StyleProperty{ StrikethroughSize: v * scale };
                break :blk StyleProperty{ StrikethroughSize: null };
            },
            .LineHeight => |lh| StyleProperty{ LineHeight: scaleLineHeight(lh, scale) },
            .VerticalAlign => |va| StyleProperty{ VerticalAlign: scaleVerticalAlign(va, scale) },
            .WordSpacing => |v| StyleProperty{ WordSpacing: v * scale },
            .LetterSpacing => |v| StyleProperty{ LetterSpacing: v * scale },
            else => _,
        };
    }
}

pub const INVALID_RESOLVED_ID: usize = std.math.maxInt(usize);

pub struct ResolvedDecoration {
    enabled: bool = false;
    offset: f32? = null;
    size: f32? = null;
    brush: TextBrush? = null;

    static fn default(): ResolvedDecoration {
        return ResolvedDecoration{};
    }

    fn eql(other: ResolvedDecoration): bool {
        return _.enabled == other.enabled &&
            nearlyEqOptF32(_.offset, other.offset) &&
            nearlyEqOptF32(_.size, other.size) &&
            eqlOptBrush(_.brush, other.brush);
    }

    fn resolvedBrush(default_brush: TextBrush): TextBrush {
        if (b := _.brush) return b;
        return default_brush;
    }
}

pub struct ResolvedStyle {
    parent: u16 = 0;
    font_stack: FontStack = FontStack.default();
    font_size: f32 = 16.0;
    font_width: FontWidth = FontWidth.NORMAL;
    font_style: FontStyle = .Normal;
    font_weight: FontWeight = FontWeight.NORMAL;
    font_variations_id: usize = INVALID_RESOLVED_ID;
    font_features_id: usize = INVALID_RESOLVED_ID;
    locale: string? = null;
    brush: TextBrush = TextBrush.default();
    underline: ResolvedDecoration = ResolvedDecoration.default();
    strikethrough: ResolvedDecoration = ResolvedDecoration.default();
    line_height: LineHeight = LineHeight{ MetricsRelative: 1.0 };
    vertical_align: VerticalAlign = .Baseline;
    word_spacing: f32 = 0.0;
    letter_spacing: f32 = 0.0;
    word_break: WordBreak = .Normal;
    line_break: LineBreak = .Normal;
    overflow_wrap: OverflowWrap = .Normal;
    text_wrap_mode: TextWrapMode = .Wrap;
    white_space_collapse: WhiteSpaceCollapse = .Collapse;
    collapsed_space: CollapsedSpace = .Space;
    text_transform: TextTransform = .None;

    static fn default(): ResolvedStyle {
        return ResolvedStyle{};
    }

    static fn fromTextStyle(raw: TextStyle, scale: f32): ResolvedStyle {
        return ResolvedStyle{
            parent: 0,
            font_stack: raw.font_stack,
            font_size: raw.font_size * scale,
            font_width: raw.font_width,
            font_style: raw.font_style,
            font_weight: raw.font_weight,
            font_variations_id: INVALID_RESOLVED_ID,
            font_features_id: INVALID_RESOLVED_ID,
            locale: null,
            brush: raw.brush,
            underline: ResolvedDecoration{
                enabled: raw.underline,
                offset: null,
                size: null,
                brush: null,
            },
            strikethrough: ResolvedDecoration{
                enabled: raw.strikethrough,
                offset: null,
                size: null,
                brush: null,
            },
            line_height: scaleLineHeight(raw.line_height, scale),
            vertical_align: .Baseline,
            word_spacing: raw.word_spacing * scale,
            letter_spacing: raw.letter_spacing * scale,
            word_break: raw.word_break,
            line_break: .Normal,
            overflow_wrap: raw.overflow_wrap,
            text_wrap_mode: raw.text_wrap_mode,
            white_space_collapse: raw.white_space_collapse,
            collapsed_space: .Space,
            text_transform: .None,
        };
    }

    fn apply(*_, prop: StyleProperty) {
        switch (prop) {
            .FontStack => |v| _.font_stack = v,
            .FontSize => |v| _.font_size = v,
            .FontWidth => |v| _.font_width = v,
            .FontStyle => |v| _.font_style = v,
            .FontWeight => |v| _.font_weight = v,
            .FontVariationsId => |v| _.font_variations_id = v,
            .FontFeaturesId => |v| _.font_features_id = v,
            .Locale => |v| _.locale = v,
            .Brush => |v| _.brush = v,
            .Underline => |v| _.underline.enabled = v,
            .UnderlineOffset => |v| _.underline.offset = v,
            .UnderlineSize => |v| _.underline.size = v,
            .UnderlineBrush => |v| _.underline.brush = v,
            .Strikethrough => |v| _.strikethrough.enabled = v,
            .StrikethroughOffset => |v| _.strikethrough.offset = v,
            .StrikethroughSize => |v| _.strikethrough.size = v,
            .StrikethroughBrush => |v| _.strikethrough.brush = v,
            .LineHeight => |v| _.line_height = v,
            .VerticalAlign => |v| _.vertical_align = v,
            .WordSpacing => |v| _.word_spacing = v,
            .LetterSpacing => |v| _.letter_spacing = v,
            .WordBreak => |v| _.word_break = v,
            .LineBreak => |v| _.line_break = v,
            .OverflowWrap => |v| _.overflow_wrap = v,
            .TextWrapMode => |v| _.text_wrap_mode = v,
            .WhiteSpaceCollapse => |v| _.white_space_collapse = v,
            .CollapsedSpace => |v| _.collapsed_space = v,
            .TextTransform => |v| _.text_transform = v,
        }
    }

    fn check(prop: StyleProperty): bool {
        return switch (prop) {
            .FontStack => |v| eqlFontStack(_.font_stack, v),
            .FontSize => |v| nearlyEqF32(_.font_size, v),
            .FontWidth => |v| nearlyEqF32(_.font_width.ratio, v.ratio),
            .FontStyle => |v| _.font_style.eql(v),
            .FontWeight => |v| nearlyEqF32(_.font_weight.value, v.value),
            .FontVariationsId => |v| _.font_variations_id == v,
            .FontFeaturesId => |v| _.font_features_id == v,
            .Locale => |v| eqlOptString(_.locale, v),
            .Brush => |v| _.brush.eql(v),
            .Underline => |v| _.underline.enabled == v,
            .UnderlineOffset => |v| nearlyEqOptF32(_.underline.offset, v),
            .UnderlineSize => |v| nearlyEqOptF32(_.underline.size, v),
            .UnderlineBrush => |v| eqlOptBrush(_.underline.brush, v),
            .Strikethrough => |v| _.strikethrough.enabled == v,
            .StrikethroughOffset => |v| nearlyEqOptF32(_.strikethrough.offset, v),
            .StrikethroughSize => |v| nearlyEqOptF32(_.strikethrough.size, v),
            .StrikethroughBrush => |v| eqlOptBrush(_.strikethrough.brush, v),
            .LineHeight => |v| eqlLineHeight(_.line_height, v),
            .VerticalAlign => |v| eqlVerticalAlign(_.vertical_align, v),
            .WordSpacing => |v| nearlyEqF32(_.word_spacing, v),
            .LetterSpacing => |v| nearlyEqF32(_.letter_spacing, v),
            .WordBreak => |v| _.word_break == v,
            .LineBreak => |v| _.line_break == v,
            .OverflowWrap => |v| _.overflow_wrap == v,
            .TextWrapMode => |v| _.text_wrap_mode == v,
            .WhiteSpaceCollapse => |v| _.white_space_collapse == v,
            .CollapsedSpace => |v| _.collapsed_space == v,
            .TextTransform => |v| _.text_transform == v,
        };
    }

    fn eql(other: ResolvedStyle): bool {
        return _.parent == other.parent &&
            eqlFontStack(_.font_stack, other.font_stack) &&
            nearlyEqF32(_.font_size, other.font_size) &&
            nearlyEqF32(_.font_width.ratio, other.font_width.ratio) &&
            _.font_style.eql(other.font_style) &&
            nearlyEqF32(_.font_weight.value, other.font_weight.value) &&
            _.font_variations_id == other.font_variations_id &&
            _.font_features_id == other.font_features_id &&
            eqlOptString(_.locale, other.locale) &&
            _.brush.eql(other.brush) &&
            _.underline.eql(other.underline) &&
            _.strikethrough.eql(other.strikethrough) &&
            eqlLineHeight(_.line_height, other.line_height) &&
            eqlVerticalAlign(_.vertical_align, other.vertical_align) &&
            nearlyEqF32(_.word_spacing, other.word_spacing) &&
            nearlyEqF32(_.letter_spacing, other.letter_spacing) &&
            _.word_break == other.word_break &&
            _.line_break == other.line_break &&
            _.overflow_wrap == other.overflow_wrap &&
            _.text_wrap_mode == other.text_wrap_mode &&
            _.white_space_collapse == other.white_space_collapse &&
            _.collapsed_space == other.collapsed_space &&
            _.text_transform == other.text_transform;
    }
}

pub const STYLE_PROPERTY_COUNT: usize = 28;

pub struct StyleSet {
    slots: [STYLE_PROPERTY_COUNT]StyleProperty? = [null; STYLE_PROPERTY_COUNT];

    static fn new(font_size: f32): StyleSet {
        let s = StyleSet{};
        s.insert(StyleProperty{ FontSize: font_size });
        return s;
    }

    static fn empty(): StyleSet {
        return StyleSet{};
    }

    fn insert(*_, prop: StyleProperty): StyleProperty? {
        const idx = prop.tagIndex();
        const prev = _.slots[idx];
        _.slots[idx] = prop;
        return prev;
    }

    fn remove(*_, idx: usize): StyleProperty? {
        if (idx >= STYLE_PROPERTY_COUNT) return null;
        const prev = _.slots[idx];
        _.slots[idx] = null;
        return prev;
    }

    fn get(idx: usize): StyleProperty? {
        if (idx >= STYLE_PROPERTY_COUNT) return null;
        return _.slots[idx];
    }

    fn clear(*_) {
        let i: usize = 0;
        while (i < STYLE_PROPERTY_COUNT) : (i += 1) {
            _.slots[i] = null;
        }
    }

    fn applyTo(target: *ResolvedStyle, scale: f32) {
        let i: usize = 0;
        while (i < STYLE_PROPERTY_COUNT) : (i += 1) {
            if (p := _.slots[i]) {
                target.apply(p.scaled(scale));
            }
        }
    }
}

pub struct StyleSpan {
    style_index: u16 = 0;
    range: StyleRange = StyleRange{};
}

pub type StyleRun = StyleSpan;

pub struct RangedStyle {
    style: ResolvedStyle = ResolvedStyle.default();
    range: StyleRange = StyleRange{};
}

pub struct RangedProperty {
    property: StyleProperty = StyleProperty{ FontSize: 16.0 };
    range: StyleRange = StyleRange{};
}

pub struct ResolveContext {
    variation_items: std.ArrayList(FontVariation) = .empty;
    variation_entries: std.ArrayList(StyleRange) = .empty;
    feature_items: std.ArrayList(FontFeature) = .empty;
    feature_entries: std.ArrayList(StyleRange) = .empty;

    static fn init(): ResolveContext {
        return ResolveContext{};
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.variation_items.deinit(allocator);
        _.variation_entries.deinit(allocator);
        _.feature_items.deinit(allocator);
        _.feature_entries.deinit(allocator);
    }

    fn clear(*_) {
        _.variation_items.clearRetainingCapacity();
        _.variation_entries.clearRetainingCapacity();
        _.feature_items.clearRetainingCapacity();
        _.feature_entries.clearRetainingCapacity();
    }

    fn internVariations(*_, allocator: std.mem.Allocator, items: []const FontVariation): usize! {
        if (items.len == 0) return INVALID_RESOLVED_ID;
        let i: usize = 0;
        while (i < _.variation_entries.items.len) : (i += 1) {
            const r = _.variation_entries.items[i];
            if (r.len() != items.len) continue;
            const existing = _.variation_items.items[r.start..r.end];
            let matched = true;
            let j: usize = 0;
            while (j < items.len) : (j += 1) {
                if (!existing[j].eql(items[j])) {
                    matched = false;
                    break;
                }
            }
            if (matched) return i;
        }
        const id = _.variation_entries.items.len;
        const start = _.variation_items.items.len;
        _.variation_items.appendSlice(allocator, items)?;
        const end = _.variation_items.items.len;
        _.variation_entries.append(allocator, StyleRange{ start: start, end: end })?;
        return id;
    }

    fn internFeatures(*_, allocator: std.mem.Allocator, items: []const FontFeature): usize! {
        if (items.len == 0) return INVALID_RESOLVED_ID;
        let i: usize = 0;
        while (i < _.feature_entries.items.len) : (i += 1) {
            const r = _.feature_entries.items[i];
            if (r.len() != items.len) continue;
            const existing = _.feature_items.items[r.start..r.end];
            let matched = true;
            let j: usize = 0;
            while (j < items.len) : (j += 1) {
                if (!existing[j].eql(items[j])) {
                    matched = false;
                    break;
                }
            }
            if (matched) return i;
        }
        const id = _.feature_entries.items.len;
        const start = _.feature_items.items.len;
        _.feature_items.appendSlice(allocator, items)?;
        const end = _.feature_items.items.len;
        _.feature_entries.append(allocator, StyleRange{ start: start, end: end })?;
        return id;
    }

    fn getVariations(id: usize): ([]const FontVariation)? {
        if (id >= _.variation_entries.items.len) return null;
        const r = _.variation_entries.items[id];
        return _.variation_items.items[r.start..r.end];
    }

    fn getFeatures(id: usize): ([]const FontFeature)? {
        if (id >= _.feature_entries.items.len) return null;
        const r = _.feature_entries.items[id];
        return _.feature_items.items[r.start..r.end];
    }
}

// ============================================================================
// WhiteSpaceCollapse & TextTransform helpers (CSS Text 4 §4.3.1)
// ============================================================================

pub fn isSegmentBreak(cp: u21): bool {
    return cp == '\n' || cp == '\r' || cp == 0x2028 || cp == 0x2029;
}

pub fn isCollapsibleWhitespace(mode: WhiteSpaceCollapse, cp: u21): bool {
    return switch (mode) {
        .Preserve => false,
        .Collapse => cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r',
        .PreserveBreaks => cp == ' ' || cp == '\t',
    };
}

fn decodeUtf8At(bytes: []const u8, pos: usize): [2]u32 {
    if (pos >= bytes.len) return [0, 0];
    const b0 = bytes[pos];
    if (b0 < 0x80) {
        return [b0 as u32, 1];
    }
    const seq_len: usize = if ((b0 & 0xE0) == 0xC0) 2 else if ((b0 & 0xF0) == 0xE0) 3 else if ((b0 & 0xF8) == 0xF0) 4 else 1;
    if (pos + seq_len > bytes.len) {
        return [0xFFFD, 1];
    }
    const decoded = std.unicode.utf8Decode(bytes[pos .. pos + seq_len]) catch 0xFFFD;
    return [decoded as u32, seq_len as u32];
}

fn endsWithSegmentBreak(bytes: []const u8): bool {
    if (bytes.len == 0) return false;
    const last = bytes[bytes.len - 1];
    if (last == '\n' || last == '\r') return true;
    if (bytes.len >= 3) {
        const b0 = bytes[bytes.len - 3];
        const b1 = bytes[bytes.len - 2];
        const b2 = bytes[bytes.len - 1];
        // U+2028 (E2 80 A8) and U+2029 (E2 80 A9)
        if (b0 == 0xE2 && b1 == 0x80 && (b2 == 0xA8 || b2 == 0xA9)) return true;
    }
    return false;
}

pub fn applyTextTransform(
    allocator: std.mem.Allocator,
    input: string,
    transform: TextTransform,
    out: *std.ArrayList(u8),
)! {
    if (transform == .None) {
        out.appendSlice(allocator, input)?;
        return;
    }
    let pos: usize = 0;
    let at_word_start = true;
    while (pos < input.len) {
        const pair = decodeUtf8At(input, pos);
        const cp: u21 = @intCast(pair[0]);
        const step: usize = @intCast(pair[1]);
        if (step == 0) break;

        let out_cp: u21 = cp;
        switch (transform) {
            .None => {},
            .Uppercase => {
                if (cp >= 'a' && cp <= 'z') {
                    out_cp = cp - 32;
                }
            },
            .Lowercase => {
                if (cp >= 'A' && cp <= 'Z') {
                    out_cp = cp + 32;
                }
            },
            .Capitalize => {
                const is_sep = cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == '-' || cp == '_';
                if (is_sep) {
                    at_word_start = true;
                } else {
                    if (at_word_start && cp >= 'a' && cp <= 'z') {
                        out_cp = cp - 32;
                    }
                    at_word_start = false;
                }
            },
            .FullWidth => {
                if (cp == 0x20) {
                    out_cp = 0x3000;
                } else if (cp >= 0x21 && cp <= 0x7E) {
                    out_cp = cp + 0xFEE0;
                }
            },
        }

        let buf: [4]u8 = [0, 0, 0, 0];
        const encoded_len = std.unicode.utf8Encode(out_cp, buf[0..]) catch 1;
        out.appendSlice(allocator, buf[0..encoded_len])?;
        pos += step;
    }
}

pub fn normalizeWhiteSpace(
    allocator: std.mem.Allocator,
    input: string,
    mode: WhiteSpaceCollapse,
    collapsed_space: CollapsedSpace,
    out: *std.ArrayList(u8),
)! {
    if (mode == .Preserve) {
        out.appendSlice(allocator, input)?;
        return;
    }
    let pos: usize = 0;
    let pending = false;
    while (pos < input.len) {
        const pair = decodeUtf8At(input, pos);
        const cp: u21 = @intCast(pair[0]);
        const step: usize = @intCast(pair[1]);
        if (step == 0) break;

        if (isCollapsibleWhitespace(mode, cp)) {
            pending = true;
            pos += step;
            continue;
        }
        if (isSegmentBreak(cp)) {
            pending = false;
            out.appendSlice(allocator, input[pos .. pos + step])?;
            pos += step;
            continue;
        }
        if (pending) {
            if (out.items.len > 0 && !endsWithSegmentBreak(out.items)) {
                out.appendSlice(allocator, collapsed_space.asStr())?;
            }
            pending = false;
        }
        out.appendSlice(allocator, input[pos .. pos + step])?;
        pos += step;
    }
}

// ============================================================================
// RangedStyleStack / RangedStyleBuilder (1:1 port of resolve/range.rs)
// ============================================================================

struct SplitRange {
    first: usize? = null;
    replace_start: usize = 0;
    replace_len: usize = 0;
    last: usize? = null;
}

fn computeSplitRange(prop: RangedProperty, spans: []const RangedStyle): SplitRange {
    let result = SplitRange{};
    if (spans.len == 0) return result;

    // Binary search for span containing prop.range.start
    let lo: usize = 0;
    let hi: usize = spans.len;
    while (lo < hi) {
        const mid = lo + ((hi - lo) / 2);
        if (spans[mid].range.start < prop.range.start) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    let start_span_index: usize = lo;
    if (start_span_index < spans.len && spans[start_span_index].range.start == prop.range.start) {
        // exact match
    } else if (start_span_index > 0) {
        start_span_index -= 1;
    }

    let end_span_index: usize = spans.len - 1;
    let i: usize = start_span_index;
    while (i < spans.len) : (i += 1) {
        if (spans[i].range.end >= prop.range.end) {
            end_span_index = i;
            break;
        }
    }

    const start_span = spans[start_span_index];
    const end_span = spans[end_span_index];
    if (start_span.range.start < prop.range.start) {
        result.first = start_span_index;
        result.replace_start = start_span_index + 1;
    } else {
        result.replace_start = start_span_index;
    }
    if (end_span.range.end > prop.range.end) {
        result.last = end_span_index;
        if (end_span_index > result.replace_start) {
            result.replace_len = end_span_index - result.replace_start;
        } else {
            result.replace_len = 0;
        }
    } else {
        const end_plus = end_span_index + 1;
        if (end_plus > result.replace_start) {
            result.replace_len = end_plus - result.replace_start;
        } else {
            result.replace_len = 0;
        }
    }
    return result;
}

pub struct RangedStyleStack {
    properties: std.ArrayList(RangedProperty) = .empty;
    scratch_styles: std.ArrayList(RangedStyle) = .empty;
    root_style: ResolvedStyle = ResolvedStyle.default();
    text_len: usize = INVALID_RESOLVED_ID;
    scale: f32 = 1.0;

    static fn init(): RangedStyleStack {
        return RangedStyleStack{};
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.properties.deinit(allocator);
        _.scratch_styles.deinit(allocator);
    }

    fn begin(*_, root_style: ResolvedStyle, text_len: usize, scale: f32) {
        _.properties.clearRetainingCapacity();
        _.scratch_styles.clearRetainingCapacity();
        _.root_style = root_style;
        _.root_style.parent = 0;
        _.text_len = text_len;
        _.scale = scale;
    }

    fn pushDefault(*_, prop: StyleProperty) {
        if (_.text_len == INVALID_RESOLVED_ID) return;
        _.root_style.apply(prop.scaled(_.scale));
    }

    fn push(*_, allocator: std.mem.Allocator, prop: StyleProperty, start: usize, end: usize)! {
        if (_.text_len == INVALID_RESOLVED_ID) return;
        const clamped = StyleRange{ start: start, end: end }.clamp(_.text_len);
        _.properties.append(allocator, RangedProperty{
            property: prop.scaled(_.scale),
            range: clamped,
        })?;
    }

    fn finish(
        *_,
        allocator: std.mem.Allocator,
        style_table: *std.ArrayList(ResolvedStyle),
        style_runs: *std.ArrayList(StyleSpan),
    )! {
        style_table.clearRetainingCapacity();
        style_runs.clearRetainingCapacity();
        if (_.text_len == INVALID_RESOLVED_ID) {
            _.properties.clearRetainingCapacity();
            _.scratch_styles.clearRetainingCapacity();
            _.root_style = ResolvedStyle.default();
            return;
        }

        _.scratch_styles.clearRetainingCapacity();
        _.scratch_styles.append(allocator, RangedStyle{
            style: _.root_style,
            range: StyleRange{ start: 0, end: _.text_len },
        })?;

        for (prop of _.properties.items) {
            if (prop.range.start > prop.range.end) continue;
            const split = computeSplitRange(prop, _.scratch_styles.items);
            let inserted: usize = 0;

            if (first := split.first) {
                if (!_.scratch_styles.items[first].style.check(prop.property)) {
                    const original_end = _.scratch_styles.items[first].range.end;
                    let new_span = _.scratch_styles.items[first];
                    _.scratch_styles.items[first].range.end = prop.range.start;
                    new_span.range.start = prop.range.start;
                    new_span.style.apply(prop.property);

                    let is_same_last = false;
                    if (last_idx := split.last) {
                        if (last_idx == first) is_same_last = true;
                    }
                    if (split.replace_len == 0 && is_same_last) {
                        let new_end_span = _.scratch_styles.items[first];
                        new_end_span.range.start = prop.range.end;
                        new_end_span.range.end = original_end;
                        new_span.range.end = prop.range.end;
                        _.scratch_styles.insert(allocator, first + 1, new_end_span)?;
                        _.scratch_styles.insert(allocator, first + 1, new_span)?;
                        continue;
                    } else {
                        _.scratch_styles.insert(allocator, first + 1, new_span)?;
                        inserted += 1;
                    }
                }
            }

            const replace_start = split.replace_start + inserted;
            const replace_end = replace_start + split.replace_len;
            let r_idx: usize = replace_start;
            while (r_idx < replace_end && r_idx < _.scratch_styles.items.len) : (r_idx += 1) {
                _.scratch_styles.items[r_idx].style.apply(prop.property);
            }

            if (last_raw := split.last) {
                const last = last_raw + inserted;
                if (last < _.scratch_styles.items.len && !_.scratch_styles.items[last].style.check(prop.property)) {
                    let new_span = _.scratch_styles.items[last];
                    _.scratch_styles.items[last].range.start = prop.range.end;
                    new_span.range.end = prop.range.end;
                    new_span.style.apply(prop.property);
                    _.scratch_styles.insert(allocator, last, new_span)?;
                }
            }
        }

        // Merge adjacent spans with identical styles
        if (_.scratch_styles.items.len > 1) {
            let prev_index: usize = 0;
            let i: usize = 1;
            while (i < _.scratch_styles.items.len) : (i += 1) {
                if (_.scratch_styles.items[prev_index].style.eql(_.scratch_styles.items[i].style)) {
                    _.scratch_styles.items[prev_index].range.end = _.scratch_styles.items[i].range.end;
                } else {
                    prev_index += 1;
                    if (prev_index != i) {
                        _.scratch_styles.items[prev_index] = _.scratch_styles.items[i];
                    }
                }
            }
            _.scratch_styles.shrinkRetainingCapacity(prev_index + 1);
        }

        // Root style is always at index 0
        style_table.append(allocator, _.root_style)?;
        for (span of _.scratch_styles.items) {
            let style_index: u16 = 0;
            if (!span.style.eql(style_table.items[0])) {
                let found: u16? = null;
                let k: usize = 1;
                while (k < style_table.items.len) : (k += 1) {
                    if (style_table.items[k].eql(span.style)) {
                        found = @intCast(k);
                        break;
                    }
                }
                if (f := found) {
                    style_index = f;
                } else {
                    style_index = @intCast(style_table.items.len);
                    style_table.append(allocator, span.style)?;
                }
            }
            style_runs.append(allocator, StyleSpan{
                style_index: style_index,
                range: span.range,
            })?;
        }

        _.properties.clearRetainingCapacity();
        _.scratch_styles.clearRetainingCapacity();
        _.root_style = ResolvedStyle.default();
        _.text_len = INVALID_RESOLVED_ID;
    }
}

pub const RangedStyleBuilder = RangedStyleStack;

// ============================================================================
// TreeStyleBuilder (1:1 port of resolve/tree.rs + builder.rs TreeBuilder)
// ============================================================================

struct StyleTreeNode {
    parent: usize? = null;
    style: ResolvedStyle = ResolvedStyle.default();
    style_id: u16? = null;
    wrappable_style_id: u16? = null;
}

struct PendingWhitespace {
    span: usize = 0;
    wrappable: bool = false;
}

pub struct TreeInlineBox {
    inline_box: InlineBox = InlineBox{},
    style_index: u16 = 0;
}

pub struct TreeStyleBuilder {
    tree: std.ArrayList(StyleTreeNode) = .empty;
    style_table: std.ArrayList(ResolvedStyle) = .empty;
    style_runs: std.ArrayList(StyleSpan) = .empty;
    text_buf: std.ArrayList(u8) = .empty;
    shaping_splits: std.ArrayList(usize) = .empty;
    inline_boxes: std.ArrayList(TreeInlineBox) = .empty;
    transform_scratch: std.ArrayList(u8) = .empty;
    current_span: usize = INVALID_RESOLVED_ID;
    pending_whitespace: PendingWhitespace? = null;
    pending_shaping_split: bool = false;
    scale: f32 = 1.0;

    static fn init(): TreeStyleBuilder {
        return TreeStyleBuilder{};
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.tree.deinit(allocator);
        _.style_table.deinit(allocator);
        _.style_runs.deinit(allocator);
        _.text_buf.deinit(allocator);
        _.shaping_splits.deinit(allocator);
        _.inline_boxes.deinit(allocator);
        _.transform_scratch.deinit(allocator);
    }

    fn begin(*_, allocator: std.mem.Allocator, root_style: ResolvedStyle, scale: f32)! {
        _.tree.clearRetainingCapacity();
        _.style_table.clearRetainingCapacity();
        _.style_runs.clearRetainingCapacity();
        _.text_buf.clearRetainingCapacity();
        _.shaping_splits.clearRetainingCapacity();
        _.inline_boxes.clearRetainingCapacity();
        _.transform_scratch.clearRetainingCapacity();
        _.pending_whitespace = null;
        _.pending_shaping_split = false;
        _.scale = scale;

        _.style_table.append(allocator, root_style)?;
        _.style_table.items[0].parent = 0;
        _.tree.append(allocator, StyleTreeNode{
            parent: null,
            style: _.style_table.items[0],
            style_id: 0,
            wrappable_style_id: null,
        })?;
        _.current_span = 0;
    }

    fn currentStyle(): ResolvedStyle {
        if (_.current_span >= _.tree.items.len) return ResolvedStyle.default();
        return _.tree.items[_.current_span].style;
    }

    fn text(): string {
        return _.text_buf.items;
    }

    fn hasPendingWhitespace(): bool {
        return _.pending_whitespace != null;
    }

    fn pushStyle(*_, allocator: std.mem.Allocator, style: ResolvedStyle)! {
        if (_.current_span == INVALID_RESOLVED_ID) return;
        _.tree.append(allocator, StyleTreeNode{
            parent: _.current_span,
            style: style,
            style_id: null,
            wrappable_style_id: null,
        })?;
        _.current_span = _.tree.items.len - 1;
    }

    fn pushStyleModification(*_, allocator: std.mem.Allocator, properties: []const StyleProperty)! {
        if (_.current_span == INVALID_RESOLVED_ID) return;
        let style = _.currentStyle();
        for (prop of properties) {
            style.apply(prop.scaled(_.scale));
        }
        _.pushStyle(allocator, style)?;
    }

    fn pushStyleSet(*_, allocator: std.mem.Allocator, set: StyleSet)! {
        if (_.current_span == INVALID_RESOLVED_ID) return;
        let style = _.currentStyle();
        set.applyTo(&style, _.scale);
        _.pushStyle(allocator, style)?;
    }

    fn popStyle(*_) {
        if (_.current_span >= _.tree.items.len) return;
        if (parent := _.tree.items[_.current_span].parent) {
            _.current_span = parent;
        }
    }

    fn pushShapingSplit(*_, allocator: std.mem.Allocator)! {
        if (_.pending_whitespace != null) {
            _.pending_shaping_split = true;
        } else {
            _.shaping_splits.append(allocator, _.text_buf.items.len)?;
        }
    }

    fn pushInlineBox(*_, allocator: std.mem.Allocator, box: InlineBox): usize! {
        _.flushPendingWhitespace(allocator)?;
        const byte_idx = _.text_buf.items.len;
        _.commitText(allocator, _.current_span, "\u{FFFC}")?;
        const style_idx = _.resolveStyleId(allocator, _.current_span)?;
        const placed = InlineBox{
            id: box.id,
            index: byte_idx,
            width: box.width,
            height: box.height,
            kind: box.kind,
            vertical_align: box.vertical_align,
        };
        _.inline_boxes.append(allocator, TreeInlineBox{
            inline_box: placed,
            style_index: style_idx,
        })?;
        return byte_idx;
    }

    fn pushText(*_, allocator: std.mem.Allocator, raw_text: string)! {
        if (raw_text.len == 0 || _.current_span >= _.tree.items.len) return;

        const span = _.current_span;
        const style = _.tree.items[span].style;

        let input_text = raw_text;
        if (style.text_transform != .None) {
            _.transform_scratch.clearRetainingCapacity();
            applyTextTransform(allocator, raw_text, style.text_transform, &_.transform_scratch)?;
            input_text = _.transform_scratch.items;
        }

        const mode = style.white_space_collapse;
        if (mode == .Preserve) {
            const first_pair = decodeUtf8At(input_text, 0);
            const first_cp: u21 = @intCast(first_pair[0]);
            if (isSegmentBreak(first_cp)) {
                _.pending_whitespace = null;
            }
            _.flushPendingWhitespace(allocator)?;
            _.commitText(allocator, span, input_text)?;
            return;
        }

        // Collapse or PreserveBreaks
        let pos: usize = 0;
        while (pos < input_text.len) {
            // Scan run of collapsible whitespace
            let ws_end = pos;
            while (ws_end < input_text.len) {
                const p = decodeUtf8At(input_text, ws_end);
                const cp: u21 = @intCast(p[0]);
                const step: usize = @intCast(p[1]);
                if (step == 0 || !isCollapsibleWhitespace(mode, cp)) break;
                ws_end += step;
            }
            if (ws_end > pos) {
                const wrappable = _.tree.items[span].style.text_wrap_mode == .Wrap;
                if (pw := _.pending_whitespace) {
                    _.pending_whitespace = PendingWhitespace{
                        span: pw.span,
                        wrappable: pw.wrappable || wrappable,
                    };
                } else {
                    _.pending_whitespace = PendingWhitespace{
                        span: span,
                        wrappable: wrappable,
                    };
                }
                pos = ws_end;
                continue;
            }

            // Check segment break
            const cur_pair = decodeUtf8At(input_text, pos);
            const cur_cp: u21 = @intCast(cur_pair[0]);
            const cur_step: usize = @intCast(cur_pair[1]);
            if (cur_step == 0) break;

            if (isSegmentBreak(cur_cp)) {
                _.pending_whitespace = null;
                _.commitText(allocator, span, input_text[pos .. pos + cur_step])?;
                pos += cur_step;
                continue;
            }

            // Scan non-collapsible, non-segment-break text run
            let txt_end = pos + cur_step;
            while (txt_end < input_text.len) {
                const p = decodeUtf8At(input_text, txt_end);
                const cp: u21 = @intCast(p[0]);
                const step: usize = @intCast(p[1]);
                if (step == 0 || isCollapsibleWhitespace(mode, cp) || isSegmentBreak(cp)) break;
                txt_end += step;
            }
            _.flushPendingWhitespace(allocator)?;
            _.commitText(allocator, span, input_text[pos..txt_end])?;
            pos = txt_end;
        }
    }

    fn flushPendingWhitespace(*_, allocator: std.mem.Allocator)! {
        let pending = PendingWhitespace{};
        if (pw := _.pending_whitespace) {
            pending = pw;
        } else {
            return;
        }
        _.pending_whitespace = null;

        if (_.text_buf.items.len == 0 || endsWithSegmentBreak(_.text_buf.items)) {
            return;
        }

        const style_index = if (pending.wrappable) _.resolveWrappableStyleId(allocator, pending.span)? else _.resolveStyleId(allocator, pending.span)?;
        const space = _.tree.items[pending.span].style.collapsed_space;
        _.commitStyledText(allocator, style_index, space.asStr())?;
    }

    fn resolveCurrentStyleId(*_, allocator: std.mem.Allocator): u16! {
        return _.resolveStyleId(allocator, _.current_span)?;
    }

    fn commitText(*_, allocator: std.mem.Allocator, span: usize, chunk: string)! {
        if (_.pending_shaping_split) {
            _.shaping_splits.append(allocator, _.text_buf.items.len)?;
            _.pending_shaping_split = false;
        }
        const style_index = _.resolveStyleId(allocator, span)?;
        _.commitStyledText(allocator, style_index, chunk)?;
    }

    fn commitStyledText(*_, allocator: std.mem.Allocator, style_index: u16, chunk: string)! {
        const start = _.text_buf.items.len;
        _.text_buf.appendSlice(allocator, chunk)?;
        const new_end = _.text_buf.items.len;
        if (_.style_runs.items.len > 0) {
            const last_idx = _.style_runs.items.len - 1;
            if (_.style_runs.items[last_idx].style_index == style_index && _.style_runs.items[last_idx].range.end == start) {
                _.style_runs.items[last_idx].range.end = new_end;
                return;
            }
        }
        _.style_runs.append(allocator, StyleSpan{
            style_index: style_index,
            range: StyleRange{ start: start, end: new_end },
        })?;
    }

    fn resolveStyleId(*_, allocator: std.mem.Allocator, span: usize): u16! {
        if (sid := _.tree.items[span].style_id) {
            return sid;
        }
        let parent_id: u16 = 0;
        if (parent := _.tree.items[span].parent) {
            parent_id = _.resolveStyleId(allocator, parent)?;
        }
        let style = _.tree.items[span].style;
        style.parent = parent_id;
        const style_id = _.pushStyleEntry(allocator, style)?;
        _.tree.items[span].style_id = style_id;
        return style_id;
    }

    fn pushStyleEntry(*_, allocator: std.mem.Allocator, style: ResolvedStyle): u16! {
        const id: u16 = @intCast(_.style_table.items.len);
        _.style_table.append(allocator, style)?;
        return id;
    }

    fn resolveWrappableStyleId(*_, allocator: std.mem.Allocator, span: usize): u16! {
        if (_.tree.items[span].style.text_wrap_mode == .Wrap) {
            return _.resolveStyleId(allocator, span)?;
        }
        if (wid := _.tree.items[span].wrappable_style_id) {
            return wid;
        }
        const span_id = _.resolveStyleId(allocator, span)?;
        let style = _.style_table.items[span_id];
        style.text_wrap_mode = .Wrap;
        const style_id = _.pushStyleEntry(allocator, style)?;
        _.tree.items[span].wrappable_style_id = style_id;
        return style_id;
    }

    fn finish(
        *_,
        allocator: std.mem.Allocator,
        style_table_out: *std.ArrayList(ResolvedStyle),
        style_runs_out: *std.ArrayList(StyleSpan),
        text_out: *std.ArrayList(u8),
    )! {
        _.pending_whitespace = null;
        _.pending_shaping_split = false;
        while (_.current_span < _.tree.items.len && _.tree.items[_.current_span].parent != null) {
            _.popStyle();
        }

        style_table_out.clearRetainingCapacity();
        style_runs_out.clearRetainingCapacity();
        text_out.clearRetainingCapacity();

        style_table_out.appendSlice(allocator, _.style_table.items)?;
        style_runs_out.appendSlice(allocator, _.style_runs.items)?;
        text_out.appendSlice(allocator, _.text_buf.items)?;

        if (style_runs_out.items.len == 0) {
            style_runs_out.append(allocator, StyleSpan{
                style_index: 0,
                range: StyleRange{ start: 0, end: 0 },
            })?;
        }
    }
}
