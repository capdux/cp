// Source: /data/dev/capsurf/vendor/parley/parley/src/resolve/{mod,range,tree}.rs, style/{mod,styleset}.rs, builder.rs
// Pure CP tree/ranged style resolution and whitespace collapsing for parley.
// 1:1 port of parley::resolve ({mod.rs, range.rs, tree.rs}) and builder.rs core logic.

import { ManagedVec } from "cap:col";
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

/// Half-open byte range `[start, end)` over source text.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct StyleRange {
    /// Inclusive start byte offset.
    start: usize = 0;
    /// Exclusive end byte offset.
    end: usize = 0;

    /// Creates a new half-open byte range `[start, end)`.
    static fn new(start: usize, end: usize): StyleRange {
        return StyleRange{ start: start, end: end };
    }

    /// Returns the length of the range in bytes, or `0` if `end <= start`.
    fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    /// Returns `true` if the range contains no bytes (`start >= end`).
    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    /// Returns `true` if `index` lies within `[start, end)`.
    fn contains(index: usize): bool {
        return index >= _.start && index < _.end;
    }

    /// Returns `true` if this range overlaps with `other`.
    fn overlaps(other: StyleRange): bool {
        return !_.isEmpty() && !other.isEmpty() && _.start < other.end && other.start < _.end;
    }

    /// Clamps both bounds to `[0, max_len]` and ensures `end >= start`.
    fn clamp(max_len: usize): StyleRange {
        let s = _.start;
        let e = _.end;
        if (s > max_len) s = max_len;
        if (e > max_len) e = max_len;
        if (e < s) e = s;
        return StyleRange{ start: s, end: e };
    }

    /// Returns `true` if both endpoints match `other`.
    fn eql(other: StyleRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// OpenType font variation axis setting (`tag`, `value`), e.g. `wght = 700.0`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FontVariation {
    /// Big-endian 4-byte OpenType axis tag (e.g. `'wght'`, `'wdth'`).
    tag: u32 = 0;
    /// Axis coordinate value.
    value: f32 = 0.0;

    /// Constructs a font variation from four ASCII tag bytes and a float value.
    static fn fromBytes(b0: u8, b1: u8, b2: u8, b3: u8, value: f32): FontVariation {
        const tag = ((b0 as u32) << 24) | ((b1 as u32) << 16) | ((b2 as u32) << 8) | (b3 as u32);
        return FontVariation{ tag: tag, value: value };
    }

    /// Returns `true` if `other` has the same axis tag and a nearly-equal value.
    fn eql(other: FontVariation): bool {
        return _.tag == other.tag && nearlyEqF32(_.value, other.value);
    }
}

/// OpenType font feature setting (`tag`, `value`), e.g. `liga = 1`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FontFeature {
    /// Big-endian 4-byte OpenType feature tag (e.g. `'liga'`, `'kern'`).
    tag: u32 = 0;
    /// Feature parameter value (`0` disables, `1` enables, `>1` selects alternate).
    value: u16 = 0;

    /// Constructs a font feature from four ASCII tag bytes and a `u16` value.
    static fn fromBytes(b0: u8, b1: u8, b2: u8, b3: u8, value: u16): FontFeature {
        const tag = ((b0 as u32) << 24) | ((b1 as u32) << 16) | ((b2 as u32) << 8) | (b3 as u32);
        return FontFeature{ tag: tag, value: value };
    }

    /// Returns `true` if `other` has the exact same feature tag and value.
    fn eql(other: FontFeature): bool {
        return _.tag == other.tag && _.value == other.value;
    }
}

/// Strictness of line-breaking rules, named for the CSS `line-break` property.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum LineBreak {
    /// User-agent default line-breaking strictness.
    Auto,
    /// The least restrictive set of line-breaking rules.
    Loose,
    /// The most common set of line-breaking rules.
    Normal,
    /// The most stringent set of line-breaking rules.
    Strict,
    /// A soft wrap opportunity around every typographic character unit (grapheme cluster).
    ///
    /// Disregards Unicode line-breaking prohibitions (such as around U+00A0, U+2060, and
    /// punctuation) and `WordBreak.KeepAll`, while still respecting mandatory breaks and
    /// `TextWrapMode`.
    Anywhere,
}

/// The character that a sequence of collapsible white space collapses to.
///
/// Only the `TreeStyleBuilder` collapses white space, using the style of the
/// span that the sequence starts in.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum CollapsedSpace {
    /// U+0020 SPACE.
    Space,
    /// U+3000 IDEOGRAPHIC SPACE, as used by CSS `text-transform: full-width`.
    IdeographicSpace,

    /// Returns the collapsed space as a UTF-8 string slice.
    fn asStr(): string {
        return switch (_) {
            .Space => " ",
            .IdeographicSpace => "\u{3000}",
        };
    }
}

/// Text case/width transformation, corresponding to CSS `text-transform`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum TextTransform {
    /// No text transformation.
    None,
    /// Transform ASCII letters to uppercase.
    Uppercase,
    /// Transform ASCII letters to lowercase.
    Lowercase,
    /// Capitalize the first letter of each word.
    Capitalize,
    /// Convert ASCII space and printable characters to full-width forms.
    FullWidth,
}

/// Returns `true` if two `f32` values are within epsilon (`0.0001`).
pub fn nearlyEqF32(a: f32, b: f32): bool {
    const diff = if (a > b) a - b else b - a;
    return diff <= 0.0001;
}

/// Returns `true` if two optional `f32` values are both null or within epsilon (`0.0001`).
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

/// Properties that define a text style.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum StyleProperty {
    /// CSS `font-family` fallback stack.
    FontStack: FontStack,
    /// Font size in layout units.
    FontSize: f32,
    /// Font width / stretch.
    FontWidth: FontWidth,
    /// Font style (normal, italic, oblique).
    FontStyle: FontStyle,
    /// Font weight.
    FontWeight: FontWeight,
    /// Interned font variation settings handle in `ResolveContext`.
    FontVariationsId: usize,
    /// Interned font feature settings handle in `ResolveContext`.
    FontFeaturesId: usize,
    /// Optional BCP-47 locale tag.
    Locale: string?,
    /// Brush for rendering text.
    Brush: TextBrush,
    /// Underline decoration enabled flag.
    Underline: bool,
    /// Offset of the underline decoration from the baseline.
    UnderlineOffset: f32?,
    /// Thickness of the underline decoration.
    UnderlineSize: f32?,
    /// Brush for rendering the underline decoration.
    UnderlineBrush: TextBrush?,
    /// Strikethrough decoration enabled flag.
    Strikethrough: bool,
    /// Offset of the strikethrough decoration from the baseline.
    StrikethroughOffset: f32?,
    /// Thickness of the strikethrough decoration.
    StrikethroughSize: f32?,
    /// Brush for rendering the strikethrough decoration.
    StrikethroughBrush: TextBrush?,
    /// Line height specification.
    LineHeight: LineHeight,
    /// Vertical alignment within the line.
    VerticalAlign: VerticalAlign,
    /// Extra spacing between words.
    WordSpacing: f32,
    /// Extra spacing between letters.
    LetterSpacing: f32,
    /// Control over where words can wrap.
    WordBreak: WordBreak,
    /// Strictness of line-breaking rules.
    LineBreak: LineBreak,
    /// Control over "emergency" line-breaking.
    OverflowWrap: OverflowWrap,
    /// Control over non-"emergency" line-breaking.
    TextWrapMode: TextWrapMode,
    /// Whitespace collapsing and hanging behavior.
    WhiteSpaceCollapse: WhiteSpaceCollapse,
    /// The character that collapsible whitespace collapses to.
    CollapsedSpace: CollapsedSpace,
    /// Text case/width transformation.
    TextTransform: TextTransform,

    /// Returns the dense discriminant index `0..STYLE_PROPERTY_COUNT` for `StyleSet` storage.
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

    /// Returns a copy of this property with length-based fields scaled by `scale`.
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

/// Sentinel handle indicating no resolved entry or uninitialized builder state.
pub const INVALID_RESOLVED_ID: usize = std.math.maxInt(usize);

/// Underline or strikethrough decoration with resolved metrics and optional brush override.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct ResolvedDecoration {
    /// True if the decoration is enabled.
    enabled: bool = false;
    /// Offset of the decoration from the baseline. If `null`, use the containing run's metrics.
    offset: f32? = null;
    /// Thickness of the decoration stroke. If `null`, use the containing run's metrics.
    size: f32? = null;
    /// Brush for the decoration. If `null`, falls back to the text brush.
    brush: TextBrush? = null;

    /// Returns the default disabled decoration.
    static fn default(): ResolvedDecoration {
        return ResolvedDecoration{};
    }

    /// Returns `true` if `other` has matching enabled state, epsilon-equal metrics, and brush.
    fn eql(other: ResolvedDecoration): bool {
        return _.enabled == other.enabled &&
            nearlyEqOptF32(_.offset, other.offset) &&
            nearlyEqOptF32(_.size, other.size) &&
            eqlOptBrush(_.brush, other.brush);
    }

    /// Returns the decoration brush override, or `default_brush` if unset.
    fn resolvedBrush(default_brush: TextBrush): TextBrush {
        if (b := _.brush) return b;
        return default_brush;
    }
}

/// Flattened group of resolved style properties stored in a shared style table.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct ResolvedStyle {
    /// Index in the style table of the enclosing span's style (the root style refers to itself).
    parent: u16 = 0;
    /// CSS `font-family` fallback stack.
    font_stack: FontStack = FontStack.default();
    /// Scaled font size in layout units.
    font_size: f32 = 16.0;
    /// Font width / stretch.
    font_width: FontWidth = FontWidth.NORMAL;
    /// Font style (normal, italic, oblique).
    font_style: FontStyle = .Normal;
    /// Font weight.
    font_weight: FontWeight = FontWeight.NORMAL;
    /// Interned font variation settings handle in `ResolveContext`.
    font_variations_id: usize = INVALID_RESOLVED_ID;
    /// Interned font feature settings handle in `ResolveContext`.
    font_features_id: usize = INVALID_RESOLVED_ID;
    /// Optional BCP-47 locale tag.
    locale: string? = null;
    /// Brush for rendering text.
    brush: TextBrush = TextBrush.default();
    /// Underline decoration.
    underline: ResolvedDecoration = ResolvedDecoration.default();
    /// Strikethrough decoration.
    strikethrough: ResolvedDecoration = ResolvedDecoration.default();
    /// Scaled line height.
    line_height: LineHeight = LineHeight{ MetricsRelative: 1.0 };
    /// Scaled vertical alignment within the line.
    vertical_align: VerticalAlign = .Baseline;
    /// Extra spacing between words.
    word_spacing: f32 = 0.0;
    /// Extra spacing between letters.
    letter_spacing: f32 = 0.0;
    /// Control over where words can wrap.
    word_break: WordBreak = .Normal;
    /// Strictness of line-breaking rules.
    line_break: LineBreak = .Normal;
    /// Control over "emergency" line-breaking.
    overflow_wrap: OverflowWrap = .Normal;
    /// Control over non-"emergency" line-breaking.
    text_wrap_mode: TextWrapMode = .Wrap;
    /// Whitespace collapsing and hanging behavior.
    white_space_collapse: WhiteSpaceCollapse = .Collapse;
    /// The character that collapsible whitespace collapses to.
    collapsed_space: CollapsedSpace = .Space;
    /// Text case/width transformation.
    text_transform: TextTransform = .None;

    /// Returns the default resolved style.
    static fn default(): ResolvedStyle {
        return ResolvedStyle{};
    }

    /// Converts an unresolved `TextStyle` into a `ResolvedStyle`, scaling length fields by `scale`.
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

    /// Applies the specified property to this style in place.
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

    /// Returns `true` if this style already matches `prop` (using epsilon comparison for floats).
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

    /// Returns `true` if all resolved style fields match `other` (with epsilon float comparison).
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

/// Total number of distinct `StyleProperty` variants stored in a `StyleSet`.
pub const STYLE_PROPERTY_COUNT: usize = 28;

/// A long-lived collection of `StyleProperty` values, containing at most one of each property.
///
/// Used by `PlainEditor` and tree builders to provide an ergonomic mutable set of styles
/// applied to text without associated byte ranges.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct StyleSet {
    /// Fixed-size slot array indexed by `StyleProperty.tagIndex()`.
    slots: [STYLE_PROPERTY_COUNT]StyleProperty? = [null; STYLE_PROPERTY_COUNT];

    /// Creates a new collection of styles initialized with `font_size`.
    static fn new(font_size: f32): StyleSet {
        let s = StyleSet{};
        s.insert(StyleProperty{ FontSize: font_size });
        return s;
    }

    /// Creates an empty style set with no properties set.
    static fn empty(): StyleSet {
        return StyleSet{};
    }

    /// Inserts `prop` into this collection, returning any overwritten value for the same property.
    fn insert(*_, prop: StyleProperty): StyleProperty? {
        const idx = prop.tagIndex();
        const prev = _.slots[idx];
        _.slots[idx] = prop;
        return prev;
    }

    /// Removes the property at discriminant slot `idx`, returning the removed value if present.
    fn remove(*_, idx: usize): StyleProperty? {
        if (idx >= STYLE_PROPERTY_COUNT) return null;
        const prev = _.slots[idx];
        _.slots[idx] = null;
        return prev;
    }

    /// Returns the property at discriminant slot `idx`, or `null` if unset or out of bounds.
    fn get(idx: usize): StyleProperty? {
        if (idx >= STYLE_PROPERTY_COUNT) return null;
        return _.slots[idx];
    }

    /// Returns the number of populated properties in this set.
    fn len(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < STYLE_PROPERTY_COUNT) : (i += 1) {
            if (_.slots[i] != null) count += 1;
        }
        return count;
    }

    /// Returns `true` if no properties are set in this collection.
    fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Clears all styles so they return to their default values.
    fn clear(*_) {
        let i: usize = 0;
        while (i < STYLE_PROPERTY_COUNT) : (i += 1) {
            _.slots[i] = null;
        }
    }

    /// Applies all populated properties in this set to `target`, scaling length values by `scale`.
    fn applyTo(target: *ResolvedStyle, scale: f32) {
        let i: usize = 0;
        while (i < STYLE_PROPERTY_COUNT) : (i += 1) {
            if (p := _.slots[i]) {
                target.apply(p.scaled(scale));
            }
        }
    }
}

/// Run that references a style in a shared style table over a byte range.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct StyleSpan {
    /// Index into the shared `ResolvedStyle` table.
    style_index: u16 = 0;
    /// Byte range in the source text covered by this style run.
    range: StyleRange = StyleRange{};
}

/// Type alias matching upstream `parley::resolve::StyleRun`.
pub type StyleRun = StyleSpan;

/// Style with an associated byte range.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct RangedStyle {
    /// Resolved style for this range.
    style: ResolvedStyle = ResolvedStyle.default();
    /// Byte range in the source text.
    range: StyleRange = StyleRange{};
}

/// Single style property override associated with a byte range.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct RangedProperty {
    /// Property value to apply.
    property: StyleProperty = StyleProperty{ FontSize: 16.0 };
    /// Byte range over which the property applies.
    range: StyleRange = StyleRange{};
}

/// Context for managing and deduplicating dynamic font variation and feature settings during layout.
pub struct ResolveContext {
    /// Flattened storage of interned font variation items.
    variation_items: ManagedVec<FontVariation> = ManagedVec<FontVariation>.init(std.heap.page_allocator);
    /// Slice ranges into `variation_items`, indexed by resolved variation handle.
    variation_entries: ManagedVec<StyleRange> = ManagedVec<StyleRange>.init(std.heap.page_allocator);
    /// Flattened storage of interned font feature items.
    feature_items: ManagedVec<FontFeature> = ManagedVec<FontFeature>.init(std.heap.page_allocator);
    /// Slice ranges into `feature_items`, indexed by resolved feature handle.
    feature_entries: ManagedVec<StyleRange> = ManagedVec<StyleRange>.init(std.heap.page_allocator);

    /// Initializes an empty `ResolveContext`.
    static fn init(): ResolveContext {
        return ResolveContext{};
    }

    /// Releases all backing allocations owned by this context.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.variation_items.deinit();
        _.variation_entries.deinit();
        _.feature_items.deinit();
        _.feature_entries.deinit();
    }

    /// Clears all interned resources while retaining allocated capacity.
    fn clear(*_) {
        _.variation_items.clearRetainingCapacity();
        _.variation_entries.clearRetainingCapacity();
        _.feature_items.clearRetainingCapacity();
        _.feature_entries.clearRetainingCapacity();
    }

    /// Interns a slice of font variations and returns its deduplicated handle ID.
    ///
    /// Returns `INVALID_RESOLVED_ID` if `items` is empty.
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
        if (_.variation_items.buf.len == 0) _.variation_items.alloc = allocator;
        if (_.variation_entries.buf.len == 0) _.variation_entries.alloc = allocator;
        _.variation_items.appendSlice(items)?;
        const end = _.variation_items.items.len;
        _.variation_entries.push(StyleRange{ start: start, end: end })?;
        return id;
    }

    /// Interns a slice of font features and returns its deduplicated handle ID.
    ///
    /// Returns `INVALID_RESOLVED_ID` if `items` is empty.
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
        if (_.feature_items.buf.len == 0) _.feature_items.alloc = allocator;
        if (_.feature_entries.buf.len == 0) _.feature_entries.alloc = allocator;
        _.feature_items.appendSlice(items)?;
        const end = _.feature_items.items.len;
        _.feature_entries.push(StyleRange{ start: start, end: end })?;
        return id;
    }

    /// Returns the slice of font variations for the specified handle, or `null` if invalid.
    fn getVariations(id: usize): ([]const FontVariation)? {
        if (id >= _.variation_entries.items.len) return null;
        const r = _.variation_entries.items[id];
        return _.variation_items.items[r.start..r.end];
    }

    /// Returns the slice of font features for the specified handle, or `null` if invalid.
    fn getFeatures(id: usize): ([]const FontFeature)? {
        if (id >= _.feature_entries.items.len) return null;
        const r = _.feature_entries.items[id];
        return _.feature_items.items[r.start..r.end];
    }
}

// ============================================================================
// WhiteSpaceCollapse & TextTransform helpers (CSS Text 4 §4.3.1)
// ============================================================================

/// Returns `true` if `cp` is a segment break (`\n`, `\r`, U+2028, U+2029), i.e. a character
/// which is a forced line break when preserved.
pub fn isSegmentBreak(cp: u21): bool {
    return cp == '\n' || cp == '\r' || cp == 0x2028 || cp == 0x2029;
}

/// Returns `true` if `cp` is collapsible whitespace under the given `WhiteSpaceCollapse` mode.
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

/// Applies CSS `text-transform` to `input` and appends the UTF-8 result into `out`.
pub fn applyTextTransform(
    allocator: std.mem.Allocator,
    input: string,
    transform: TextTransform,
    out: *ManagedVec<u8>,
)! {
    if (out.buf.len == 0) out.alloc = allocator;
    if (transform == .None) {
        out.appendSlice(input)?;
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
        out.appendSlice(buf[0..encoded_len])?;
        pos += step;
    }
}

/// Collapses whitespace in `input` according to CSS Text 4 §4.3.1 (`mode` and `collapsed_space`)
/// and appends the normalized UTF-8 text into `out`.
pub fn normalizeWhiteSpace(
    allocator: std.mem.Allocator,
    input: string,
    mode: WhiteSpaceCollapse,
    collapsed_space: CollapsedSpace,
    out: *ManagedVec<u8>,
)! {
    if (out.buf.len == 0) out.alloc = allocator;
    if (mode == .Preserve) {
        out.appendSlice(input)?;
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
            out.appendSlice(input[pos .. pos + step])?;
            pos += step;
            continue;
        }
        if (pending) {
            if (out.items.len > 0 && !endsWithSegmentBreak(out.items)) {
                out.appendSlice(collapsed_space.asStr())?;
            }
            pending = false;
        }
        out.appendSlice(input[pos .. pos + step])?;
        pos += step;
    }
}

// ============================================================================
// RangedStyleStack / RangedStyleBuilder (1:1 port of resolve/range.rs)
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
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

/// Builder for constructing an ordered sequence of non-overlapping ranged
/// styles from a collection of ranged style properties.
pub struct RangedStyleStack {
    /// Queued ranged property overrides awaiting resolution in `finish`.
    properties: ManagedVec<RangedProperty> = ManagedVec<RangedProperty>.init(std.heap.page_allocator);
    /// Scratch buffer of non-overlapping ranged styles built during `finish`.
    scratch_styles: ManagedVec<RangedStyle> = ManagedVec<RangedStyle>.init(std.heap.page_allocator);
    /// Default root style applied to all text unless overridden.
    root_style: ResolvedStyle = ResolvedStyle.default();
    /// Byte length of the target text, or `INVALID_RESOLVED_ID` before `begin` is called.
    text_len: usize = INVALID_RESOLVED_ID;
    /// Layout scale factor applied to length-based properties.
    scale: f32 = 1.0;

    /// Initializes a reusable `RangedStyleStack` in the unbegun state.
    static fn init(): RangedStyleStack {
        return RangedStyleStack{};
    }

    /// Releases all backing allocations owned by this builder.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.properties.deinit();
        _.scratch_styles.deinit();
    }

    /// Prepares the builder for accepting ranged properties for text of length `text_len`.
    ///
    /// The provided `root_style` is the default style applied to all text unless overridden.
    fn begin(*_, root_style: ResolvedStyle, text_len: usize, scale: f32) {
        _.properties.clearRetainingCapacity();
        _.scratch_styles.clearRetainingCapacity();
        _.root_style = root_style;
        _.root_style.parent = 0;
        _.text_len = text_len;
        _.scale = scale;
    }

    /// Changes a property of the root style, which covers the full range of text.
    fn pushDefault(*_, prop: StyleProperty) {
        if (_.text_len == INVALID_RESOLVED_ID) return;
        _.root_style.apply(prop.scaled(_.scale));
    }

    /// Overrides a property for the specified byte range `[start, end)` (clamped to `text_len`).
    fn push(*_, allocator: std.mem.Allocator, prop: StyleProperty, start: usize, end: usize)! {
        if (_.text_len == INVALID_RESOLVED_ID) return;
        const clamped = StyleRange{ start: start, end: end }.clamp(_.text_len);
        if (_.properties.buf.len == 0) _.properties.alloc = allocator;
        _.properties.push(RangedProperty{
            property: prop.scaled(_.scale),
            range: clamped,
        })?;
    }

    /// Computes the deduplicated `style_table` and non-overlapping `style_runs` for all pushed properties.
    fn finish(
        *_,
        allocator: std.mem.Allocator,
        style_table: *ManagedVec<ResolvedStyle>,
        style_runs: *ManagedVec<StyleSpan>,
    )! {
        if (_.scratch_styles.buf.len == 0) _.scratch_styles.alloc = allocator;
        if (style_table.buf.len == 0) style_table.alloc = allocator;
        if (style_runs.buf.len == 0) style_runs.alloc = allocator;
        style_table.clearRetainingCapacity();
        style_runs.clearRetainingCapacity();
        if (_.text_len == INVALID_RESOLVED_ID) {
            _.properties.clearRetainingCapacity();
            _.scratch_styles.clearRetainingCapacity();
            _.root_style = ResolvedStyle.default();
            return;
        }

        _.scratch_styles.clearRetainingCapacity();
        _.scratch_styles.push(RangedStyle{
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
            _.scratch_styles.truncate(prev_index + 1);
        }

        // The root style is always at index 0 and is the parent of every other style.
        style_table.push(_.root_style)?;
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
                    style_table.push(span.style)?;
                }
            }
            style_runs.push(StyleSpan{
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

/// Alias matching upstream `parley::resolve::RangedStyleBuilder`.
pub const RangedStyleBuilder = RangedStyleStack;

// ============================================================================
// TreeStyleBuilder (1:1 port of resolve/tree.rs + builder.rs TreeBuilder)
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
struct StyleTreeNode {
    /// Index of the parent node in `TreeStyleBuilder.tree`, or `null` for the root node.
    parent: usize? = null;
    /// Resolved style for this tree node.
    style: ResolvedStyle = ResolvedStyle.default();
    /// Materialized index in `style_table` once text has been committed for this span.
    style_id: u16? = null;
    /// The style's id when used for whitespace that wrapping is allowed after, which differs
    /// from `style_id` only for spans that disable wrapping.
    wrappable_style_id: u16? = null;
}

/// A collapsible whitespace sequence that has not been committed yet.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
struct PendingWhitespace {
    /// The span the sequence started in, which the collapsed space is attributed to.
    span: usize = 0;
    /// Whether any of the collapsed whitespace came from a span that allows wrapping, in which
    /// case the collapsed space is a soft wrap opportunity.
    wrappable: bool = false;
}

/// An `InlineBox` recorded by `TreeStyleBuilder` together with its enclosing span's style index.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct TreeInlineBox {
    /// The inline box geometry and byte index (pointing to its U+FFFC placeholder).
    inline_box: InlineBox = InlineBox{},
    /// Style index of the span containing the box, against which `vertical_align` resolves.
    style_index: u16 = 0;
}

/// Builder for constructing a hierarchical tree of styles and white-space-collapsed text.
pub struct TreeStyleBuilder {
    /// Stack/tree of pushed style spans.
    tree: ManagedVec<StyleTreeNode> = ManagedVec<StyleTreeNode>.init(std.heap.page_allocator);
    /// Materialized style table (root style is always at index `0`).
    style_table: ManagedVec<ResolvedStyle> = ManagedVec<ResolvedStyle>.init(std.heap.page_allocator);
    /// Emitted style runs referencing `style_table`.
    style_runs: ManagedVec<StyleSpan> = ManagedVec<StyleSpan>.init(std.heap.page_allocator);
    /// White-space-processed UTF-8 text buffer.
    text_buf: ManagedVec<u8> = ManagedVec<u8>.init(std.heap.page_allocator);
    /// Byte offsets where explicit shaping splits were requested.
    shaping_splits: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator);
    /// Inline boxes emitted as U+FFFC placeholders along with their enclosing style indices.
    inline_boxes: ManagedVec<TreeInlineBox> = ManagedVec<TreeInlineBox>.init(std.heap.page_allocator);
    /// Scratch buffer used when applying `TextTransform`.
    transform_scratch: ManagedVec<u8> = ManagedVec<u8>.init(std.heap.page_allocator);
    /// Index of the active span node in `tree`.
    current_span: usize = INVALID_RESOLVED_ID;
    /// The span that a not-yet-committed collapsible whitespace sequence belongs to.
    ///
    /// Collapsible whitespace is only committed once it is known to be followed by content in the
    /// same inline formatting context, so that it can collapse across span and inline box
    /// boundaries and be removed at the end of the text.
    pending_whitespace: PendingWhitespace? = null;
    /// Whether `pushShapingSplit` was called while whitespace was pending.
    pending_shaping_split: bool = false;
    /// Layout scale factor applied to length-based properties.
    scale: f32 = 1.0;

    /// Initializes a reusable `TreeStyleBuilder`.
    static fn init(): TreeStyleBuilder {
        return TreeStyleBuilder{};
    }

    /// Releases all backing allocations owned by this builder.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.tree.deinit();
        _.style_table.deinit();
        _.style_runs.deinit();
        _.text_buf.deinit();
        _.shaping_splits.deinit();
        _.inline_boxes.deinit();
        _.transform_scratch.deinit();
    }

    /// Prepares the builder for accepting a tree of styles and text.
    ///
    /// The provided `root_style` is materialized at index `0` so it acts as the parent of every
    /// other style and as the strut for otherwise empty lines.
    fn begin(*_, allocator: std.mem.Allocator, root_style: ResolvedStyle, scale: f32)! {
        if (_.tree.buf.len == 0) _.tree.alloc = allocator;
        if (_.style_table.buf.len == 0) _.style_table.alloc = allocator;
        if (_.style_runs.buf.len == 0) _.style_runs.alloc = allocator;
        if (_.text_buf.buf.len == 0) _.text_buf.alloc = allocator;
        if (_.shaping_splits.buf.len == 0) _.shaping_splits.alloc = allocator;
        if (_.inline_boxes.buf.len == 0) _.inline_boxes.alloc = allocator;
        if (_.transform_scratch.buf.len == 0) _.transform_scratch.alloc = allocator;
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

        _.style_table.push(root_style)?;
        _.style_table.items[0].parent = 0;
        _.tree.push(StyleTreeNode{
            parent: null,
            style: _.style_table.items[0],
            style_id: 0,
            wrappable_style_id: null,
        })?;
        _.current_span = 0;
    }

    /// Returns the style of the span that text is currently being pushed into.
    fn currentStyle(): ResolvedStyle {
        if (_.current_span >= _.tree.items.len) return ResolvedStyle.default();
        return _.tree.items[_.current_span].style;
    }

    /// Returns the white-space-processed text accumulated so far.
    fn text(): string {
        return _.text_buf.items;
    }

    /// Returns `true` if the text so far is followed by pending collapsible whitespace.
    fn hasPendingWhitespace(): bool {
        return _.pending_whitespace != null;
    }

    /// Begins a child span with the given `style`, which subsequent text is attributed to.
    fn pushStyle(*_, allocator: std.mem.Allocator, style: ResolvedStyle)! {
        if (_.current_span == INVALID_RESOLVED_ID) return;
        _.tree.push(StyleTreeNode{
            parent: _.current_span,
            style: style,
            style_id: null,
            wrappable_style_id: null,
        })?;
        _.current_span = _.tree.items.len - 1;
    }

    /// Begins a child span with the current style modified by `properties`.
    fn pushStyleModification(*_, allocator: std.mem.Allocator, properties: []const StyleProperty)! {
        if (_.current_span == INVALID_RESOLVED_ID) return;
        let style = _.currentStyle();
        for (prop of properties) {
            style.apply(prop.scaled(_.scale));
        }
        _.pushStyle(allocator, style)?;
    }

    /// Begins a child span with the current style modified by all properties in `set`.
    fn pushStyleSet(*_, allocator: std.mem.Allocator, set: StyleSet)! {
        if (_.current_span == INVALID_RESOLVED_ID) return;
        let style = _.currentStyle();
        set.applyTo(&style, _.scale);
        _.pushStyle(allocator, style)?;
    }

    /// Ends the current span, returning to its parent span.
    fn popStyle(*_) {
        if (_.current_span >= _.tree.items.len) return;
        if (parent := _.tree.items[_.current_span].parent) {
            _.current_span = parent;
        }
    }

    /// Records a shaping boundary at the current text position (deferred if whitespace is pending).
    fn pushShapingSplit(*_, allocator: std.mem.Allocator)! {
        if (_.pending_whitespace != null) {
            _.pending_shaping_split = true;
        } else {
            _.shaping_splits.push(_.text_buf.items.len)?;
        }
    }

    /// Appends a U+FFFC OBJECT REPLACEMENT CHARACTER representing `box` to the current span
    /// and returns its byte offset in the processed text buffer.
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
        _.inline_boxes.push(TreeInlineBox{
            inline_box: placed,
            style_index: style_idx,
        })?;
        return byte_idx;
    }

    /// Applies text-transform and white-space processing to `raw_text` in the current span and
    /// commits the result, leaving any trailing collapsible whitespace pending.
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
                // Pending whitespace is always from a `Collapse` or `PreserveBreaks` span, and
                // following CSS Text 4 §4.3.1 Rule 1 must be removed before a preserved segment break.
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
                // The collapsed space is attributed to the span the whitespace sequence started in,
                // but is a wrap opportunity if any span in the sequence allows wrapping.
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
                // Collapsible whitespace immediately preceding a segment break is removed.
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

    /// Resolves a pending collapsible whitespace sequence, committing a single space for it if it
    /// is followed by content that it can collapse into, and dropping it otherwise.
    fn flushPendingWhitespace(*_, allocator: std.mem.Allocator)! {
        let pending = PendingWhitespace{};
        if (pw := _.pending_whitespace) {
            pending = pw;
        } else {
            return;
        }
        _.pending_whitespace = null;

        // Whitespace at the start of the inline formatting context or immediately following a
        // preserved segment break is removed.
        if (_.text_buf.items.len == 0 || endsWithSegmentBreak(_.text_buf.items)) {
            return;
        }

        const style_index = if (pending.wrappable) _.resolveWrappableStyleId(allocator, pending.span)? else _.resolveStyleId(allocator, pending.span)?;
        const space = _.tree.items[pending.span].style.collapsed_space;
        _.commitStyledText(allocator, style_index, space.asStr())?;
    }

    /// Returns the style table index of the span that text is currently being pushed into.
    fn resolveCurrentStyleId(*_, allocator: std.mem.Allocator): u16! {
        return _.resolveStyleId(allocator, _.current_span)?;
    }

    /// Appends already white-space-processed `chunk` to the buffer, attributed to `span`.
    fn commitText(*_, allocator: std.mem.Allocator, span: usize, chunk: string)! {
        if (_.pending_shaping_split) {
            _.shaping_splits.push(_.text_buf.items.len)?;
            _.pending_shaping_split = false;
        }
        const style_index = _.resolveStyleId(allocator, span)?;
        _.commitStyledText(allocator, style_index, chunk)?;
    }

    /// Appends already white-space-processed `chunk` to the buffer with the given `style_index`.
    fn commitStyledText(*_, allocator: std.mem.Allocator, style_index: u16, chunk: string)! {
        const start = _.text_buf.items.len;
        _.text_buf.appendSlice(chunk)?;
        const new_end = _.text_buf.items.len;
        if (_.style_runs.items.len > 0) {
            const last_idx = _.style_runs.items.len - 1;
            if (_.style_runs.items[last_idx].style_index == style_index && _.style_runs.items[last_idx].range.end == start) {
                _.style_runs.items[last_idx].range.end = new_end;
                return;
            }
        }
        _.style_runs.push(StyleSpan{
            style_index: style_index,
            range: StyleRange{ start: start, end: new_end },
        })?;
    }

    /// Returns the index of `span`'s style in `style_table`, materializing ancestors first so
    /// every parent style has a strictly lower index than its descendants.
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
        _.style_table.push(style)?;
        return id;
    }

    /// Returns the index of `span`'s style with wrapping enabled, materializing it if necessary.
    fn resolveWrappableStyleId(*_, allocator: std.mem.Allocator, span: usize): u16! {
        if (_.tree.items[span].style.text_wrap_mode == .Wrap) {
            return _.resolveStyleId(allocator, span)?;
        }
        if (wid := _.tree.items[span].wrappable_style_id) {
            return wid;
        }
        // Materialize the span itself first so the wrappable variant shares its parent.
        const span_id = _.resolveStyleId(allocator, span)?;
        let style = _.style_table.items[span_id];
        style.text_wrap_mode = .Wrap;
        const style_id = _.pushStyleEntry(allocator, style)?;
        _.tree.items[span].wrappable_style_id = style_id;
        return style_id;
    }

    /// Finalizes the tree builder and writes the style table, style runs, and final text buffer.
    fn finish(
        *_,
        allocator: std.mem.Allocator,
        style_table_out: *ManagedVec<ResolvedStyle>,
        style_runs_out: *ManagedVec<StyleSpan>,
        text_out: *ManagedVec<u8>,
    )! {
        if (style_table_out.buf.len == 0) style_table_out.alloc = allocator;
        if (style_runs_out.buf.len == 0) style_runs_out.alloc = allocator;
        if (text_out.buf.len == 0) text_out.alloc = allocator;
        _.pending_whitespace = null;
        _.pending_shaping_split = false;
        while (_.current_span < _.tree.items.len && _.tree.items[_.current_span].parent != null) {
            _.popStyle();
        }

        style_table_out.clearRetainingCapacity();
        style_runs_out.clearRetainingCapacity();
        text_out.clearRetainingCapacity();

        style_table_out.appendSlice(_.style_table.items)?;
        style_runs_out.appendSlice(_.style_runs.items)?;
        text_out.appendSlice(_.text_buf.items)?;

        if (style_runs_out.items.len == 0) {
            // If there is no text, the layout still needs the root style (e.g. to size a cursor).
            style_runs_out.push(StyleSpan{
                style_index: 0,
                range: StyleRange{ start: 0, end: 0 },
            })?;
        }
    }
}
