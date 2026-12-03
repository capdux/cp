// Source: /data/dev/capsurf/vendor/parley/parley/src/style/{mod,brush,font}.rs, inline_box.rs, layout/{mod,alignment}.rs, parlance/src/{font,generic_family,text}.rs
// Pure CP style and property definitions for parley text layout engine.
// Aligned with crates.io:parley 0.11.0.

/// Generic font families, named after CSS.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GenericFamily {
    /// Glyphs have finishing strokes, flared or tapering ends, or have actual serifed endings.
    Serif,
    /// Glyphs have stroke endings that are plain.
    SansSerif,
    /// All glyphs have the same fixed width.
    Monospace,
    /// Glyphs in cursive fonts generally have either joining strokes or other
    /// cursive characteristics beyond those of italic typefaces. The glyphs
    /// are partially or completely connected, and the result looks more like
    /// handwritten pen or brush writing than printed letter work.
    Cursive,
    /// Decorative fonts with playful representations of characters.
    Fantasy,
    /// Glyphs are taken from the default user interface font on a given platform.
    SystemUi,
    /// Fonts that are specifically designed to render emoji.
    Emoji,
}

/// Named or generic font family descriptor.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FontFamily {
    /// A font family specified by name (e.g. `"Inter"`, `"Roboto"`).
    Named: string,
    /// A CSS generic font family (e.g. `serif`, `sans-serif`, `monospace`).
    Generic: GenericFamily,

    /// Creates a named font family entry.
    pub static fn named(family_name: string): FontFamily {
        return FontFamily{ Named: family_name };
    }

    /// Creates a generic font family entry.
    pub static fn generic(g: GenericFamily): FontFamily {
        return FontFamily{ Generic: g };
    }
}

/// Maximum number of font families stored inline in a [`FontStack`].
pub const MAX_FONT_STACK_FAMILIES: usize = 8;

/// Ordered fallback list of CSS `font-family` entries stored inline without heap allocation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FontStack {
    /// Inline buffer of font family entries.
    families: [MAX_FONT_STACK_FAMILIES]FontFamily = [
        FontFamily{ Generic: .SansSerif },
        FontFamily{ Generic: .SansSerif },
        FontFamily{ Generic: .SansSerif },
        FontFamily{ Generic: .SansSerif },
        FontFamily{ Generic: .SansSerif },
        FontFamily{ Generic: .SansSerif },
        FontFamily{ Generic: .SansSerif },
        FontFamily{ Generic: .SansSerif },
    ];
    /// Number of active entries in `families`.
    len: usize = 1;

    /// Returns the default font stack containing a single `sans-serif` generic family.
    pub static fn default(): FontStack {
        return FontStack{};
    }

    /// Creates a font stack containing a single generic font family.
    pub static fn fromGeneric(g: GenericFamily): FontStack {
        let s = FontStack{};
        s.families[0] = FontFamily{ Generic: g };
        s.len = 1;
        return s;
    }

    /// Creates a font stack containing a single named font family.
    pub static fn fromNamed(name: string): FontStack {
        let s = FontStack{};
        s.families[0] = FontFamily{ Named: name };
        s.len = 1;
        return s;
    }

    /// Creates a font stack from a slice of font families, truncating to `MAX_FONT_STACK_FAMILIES`.
    pub static fn fromSlice(items: []const FontFamily): FontStack {
        let s = FontStack{};
        if (items.len == 0) {
            return s;
        }
        const n = if (items.len > MAX_FONT_STACK_FAMILIES) MAX_FONT_STACK_FAMILIES else items.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            s.families[i] = items[i];
        }
        s.len = n;
        return s;
    }

    /// Appends a fallback font family if capacity remains.
    pub fn push(*_, fam: FontFamily) {
        if (_.len < MAX_FONT_STACK_FAMILIES) {
            _.families[_.len] = fam;
            _.len += 1;
        }
    }

    /// Returns a slice of the active font families in priority order.
    pub fn slice(): []const FontFamily {
        return _.families[0.._.len];
    }
}

/// Visual weight class of a font, typically on a scale from 1.0 to 1000.0.
///
/// The default value is `FontWeight.NORMAL` (`400.0`).
/// In variable fonts, this corresponds to the `wght` axis and CSS `font-weight`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FontWeight {
    /// Underlying numeric weight value in the range `1.0..=1000.0`.
    value: f32 = 400.0;

    /// Weight value of 100.
    pub const THIN: FontWeight = FontWeight{ value: 100.0 };
    /// Weight value of 200.
    pub const EXTRA_LIGHT: FontWeight = FontWeight{ value: 200.0 };
    /// Weight value of 300.
    pub const LIGHT: FontWeight = FontWeight{ value: 300.0 };
    /// Weight value of 350.
    pub const SEMI_LIGHT: FontWeight = FontWeight{ value: 350.0 };
    /// Weight value of 400. This is the default value.
    pub const NORMAL: FontWeight = FontWeight{ value: 400.0 };
    /// Weight value of 500.
    pub const MEDIUM: FontWeight = FontWeight{ value: 500.0 };
    /// Weight value of 600.
    pub const SEMI_BOLD: FontWeight = FontWeight{ value: 600.0 };
    /// Weight value of 700.
    pub const BOLD: FontWeight = FontWeight{ value: 700.0 };
    /// Weight value of 800.
    pub const EXTRA_BOLD: FontWeight = FontWeight{ value: 800.0 };
    /// Weight value of 900.
    pub const BLACK: FontWeight = FontWeight{ value: 900.0 };
    /// Weight value of 950.
    pub const EXTRA_BLACK: FontWeight = FontWeight{ value: 950.0 };

    /// Creates a new weight value clamped to the valid CSS range `[1.0, 1000.0]`.
    pub static fn new(w: f32): FontWeight {
        let v = w;
        if (v < 1.0) v = 1.0;
        if (v > 1000.0) v = 1000.0;
        return FontWeight{ value: v };
    }

    /// Returns `true` if the weight is semi-bold (`600.0`) or heavier.
    pub fn isBold(): bool {
        return _.value >= 600.0;
    }
}

/// Visual style or "slope" of a font.
///
/// In variable fonts, this corresponds to the `ital` and `slnt` axes and CSS `font-style`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum FontStyle {
    /// An upright or "roman" style.
    Normal,
    /// Generally a slanted style, originally based on semi-cursive forms.
    ///
    /// This often has a different structure from the normal style.
    Italic,
    /// `oblique` with an angle in degrees.
    Oblique: f32,

    /// Returns the upright (`Normal`) font style.
    pub static fn normal(): FontStyle {
        return .Normal;
    }

    /// Returns the `Italic` font style.
    pub static fn italic(): FontStyle {
        return .Italic;
    }

    /// Creates an `Oblique` font style with the given slant angle in degrees.
    pub static fn oblique(degrees: f32): FontStyle {
        return FontStyle{ Oblique: degrees };
    }

    /// Returns `true` if this style is italic or has a non-zero oblique slant angle.
    pub fn isSlanted(): bool {
        return switch (_) {
            .Normal => false,
            .Italic => true,
            .Oblique => |deg| deg != 0.0,
        };
    }

    /// Returns `true` if `other` represents the exact same font style and slant angle.
    pub fn eql(other: FontStyle): bool {
        return switch (_) {
            .Normal => switch (other) {
                .Normal => true,
                else => false,
            },
            .Italic => switch (other) {
                .Italic => true,
                else => false,
            },
            .Oblique => |a| switch (other) {
                .Oblique => |b| a == b,
                else => false,
            },
        };
    }
}

/// Visual width of a font — a relative change from the normal aspect ratio, typically in the
/// range `0.5` to `2.0`.
///
/// The default value is `FontWidth.NORMAL` (`1.0`).
/// In variable fonts, this corresponds to the `wdth` axis and CSS `font-width` / `font-stretch`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct FontWidth {
    /// Relative width ratio where `1.0` is normal width.
    ratio: f32 = 1.0;

    /// Width that is 50% of normal.
    pub const ULTRA_CONDENSED: FontWidth = FontWidth{ ratio: 0.5 };
    /// Width that is 62.5% of normal.
    pub const EXTRA_CONDENSED: FontWidth = FontWidth{ ratio: 0.625 };
    /// Width that is 75% of normal.
    pub const CONDENSED: FontWidth = FontWidth{ ratio: 0.75 };
    /// Width that is 87.5% of normal.
    pub const SEMI_CONDENSED: FontWidth = FontWidth{ ratio: 0.875 };
    /// Width that is 100% of normal. This is the default value.
    pub const NORMAL: FontWidth = FontWidth{ ratio: 1.0 };
    /// Width that is 112.5% of normal.
    pub const SEMI_EXPANDED: FontWidth = FontWidth{ ratio: 1.125 };
    /// Width that is 125% of normal.
    pub const EXPANDED: FontWidth = FontWidth{ ratio: 1.25 };
    /// Width that is 150% of normal.
    pub const EXTRA_EXPANDED: FontWidth = FontWidth{ ratio: 1.5 };
    /// Width that is 200% of normal.
    pub const ULTRA_EXPANDED: FontWidth = FontWidth{ ratio: 2.0 };

    /// Creates a new width value with the given ratio, clamped to `[0.25, 4.0]`.
    pub static fn fromRatio(r: f32): FontWidth {
        let v = r;
        if (v < 0.25) v = 0.25;
        if (v > 4.0) v = 4.0;
        return FontWidth{ ratio: v };
    }

    /// Creates a width value from a percentage (e.g. `100.0` for normal).
    pub static fn fromPercentage(p: f32): FontWidth {
        return FontWidth.fromRatio(p / 100.0);
    }

    /// Returns the width value as a percentage.
    pub fn percentage(): f32 {
        return _.ratio * 100.0;
    }

    /// Returns `true` if the width is normal (`1.0`).
    pub fn isNormal(): bool {
        return _.ratio == FontWidth.NORMAL.ratio;
    }

    /// Returns `true` if the width is condensed (less than normal).
    pub fn isCondensed(): bool {
        return _.ratio < FontWidth.NORMAL.ratio;
    }

    /// Returns `true` if the width is expanded (greater than normal).
    pub fn isExpanded(): bool {
        return _.ratio > FontWidth.NORMAL.ratio;
    }
}

/// The height that this text takes up. The default is `MetricsRelative(1.0)`, which is the given
/// font's preferred line height.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LineHeight {
    /// Line height specified as a multiple of the font size. This is how the CSS `line-height`
    /// property behaves if given a unitless number. Useful when using system-defined generic
    /// font families and consistent cross-platform line heights are desired.
    FontSizeRelative: f32,
    /// Line height specified in absolute layout units. Useful for ensuring all lines are
    /// spaced a whole number of pixels apart, or fitting lines into a given layout container.
    Absolute: f32,
    /// The line's height is a multiple of the "line height" defined by the font's metrics — the sum
    /// of the ascender height, descender height, and line gap / leading.
    MetricsRelative: f32,

    /// The recommended `LineHeight` for CSS's `line-height: normal`.
    pub const NORMAL: LineHeight = LineHeight{ MetricsRelative: 1.0 };

    /// Returns the default line height (`MetricsRelative(1.0)`).
    pub static fn default(): LineHeight {
        return LineHeight.NORMAL;
    }

    /// Creates a font-size-relative line height multiplier.
    pub static fn fontSizeRelative(factor: f32): LineHeight {
        return LineHeight{ FontSizeRelative: factor };
    }

    /// Creates an absolute line height in layout units.
    pub static fn absolute(px: f32): LineHeight {
        return LineHeight{ Absolute: px };
    }

    /// Creates a font-metrics-relative line height multiplier.
    pub static fn metricsRelative(factor: f32): LineHeight {
        return LineHeight{ MetricsRelative: factor };
    }

    /// Scales absolute line height by `factor`; relative variants are returned unchanged.
    pub fn scale(factor: f32): LineHeight {
        return switch (_) {
            .Absolute => |px| LineHeight{ Absolute: px * factor },
            else => _,
        };
    }

    /// Resolves the line height in layout units for text at `font_size` with `metrics_line_height`.
    pub fn resolve(font_size: f32, metrics_line_height: f32): f32 {
        return switch (_) {
            .FontSizeRelative => |factor| font_size * factor,
            .Absolute => |px| px,
            .MetricsRelative => |factor| metrics_line_height * factor,
        };
    }
}

/// Control over "emergency" line-breaking, named for CSS `overflow-wrap`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum OverflowWrap {
    /// Even with extremely long words, lines can only break at places specified in `WordBreak`.
    Normal,
    /// Words may be broken at an arbitrary point if needed.
    Anywhere,
    /// Like `Anywhere`, but treated differently for min-content sizing in some engines.
    BreakWord,
}

/// Control over word breaking, named for CSS `word-break`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum WordBreak {
    /// Customary word-breaking rules.
    Normal,
    /// Breaking is allowed within "words".
    BreakAll,
    /// Breaking is forbidden within "words".
    KeepAll,
}

/// Whitespace collapsing and hanging behavior, named for CSS `white-space-collapse`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum WhiteSpaceCollapse {
    /// Collapse whitespace, including ASCII segment breaks, to a single space.
    Collapse,
    /// Preserve spaces, tabs, and segment breaks.
    Preserve,
    /// Collapse spaces and tabs while preserving segment breaks.
    PreserveBreaks,
}

/// Control over non-"emergency" line-breaking, named for CSS `text-wrap-mode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum TextWrapMode {
    /// Wrap as needed to prevent overflow.
    Wrap,
    /// Do not wrap at soft-wrap opportunities.
    NoWrap,
}

/// The paragraph's base direction.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum BaseDirection {
    /// Left-to-right.
    Ltr,
    /// Right-to-left.
    Rtl,
    /// Choose direction automatically (commonly "first-strong").
    Auto,
}

/// Horizontal alignment of a layout within its container.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum Alignment {
    /// Equivalent to `Left` for LTR text and `Right` for RTL text.
    Start,
    /// Equivalent to `Right` for LTR text and `Left` for RTL text.
    End,
    /// Align content to the left edge.
    ///
    /// For direction-aware alignment, use `Start` or `End` instead.
    Left,
    /// Align content to the right edge.
    ///
    /// For direction-aware alignment, use `Start` or `End` instead.
    Right,
    /// Align each line centered within the container.
    Center,
    /// Justify each line by spacing out content.
    ///
    /// The last line of a paragraph is start-aligned instead.
    Justify,
}

/// Additional options to fine tune alignment.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct AlignmentOptions {
    /// If `true`, end and center alignment apply even when line contents are wider than the
    /// alignment width. If `false`, overflowing lines fall back to `Alignment.Start`.
    align_when_overflowing: bool = true;

    /// Returns the default alignment options (`align_when_overflowing: true`).
    pub static fn default(): AlignmentOptions {
        return AlignmentOptions{ align_when_overflowing: true };
    }
}

/// Options controlling text-indent behavior, corresponding to CSS `text-indent` keywords.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct IndentOptions {
    /// If `true`, indent also applies after every hard line break, not just to the first line.
    /// Corresponds to the CSS `each-line` keyword. Defaults to `false`.
    each_line: bool = false;
    /// If `true`, inverts which lines are indented: continuation lines are indented
    /// instead of the first line(s). Corresponds to the CSS `hanging` keyword. Defaults to `false`.
    hanging: bool = false;

    /// Returns the default indent options (`each_line: false`, `hanging: false`).
    pub static fn default(): IndentOptions {
        return IndentOptions{ each_line: false, hanging: false };
    }

    /// Computes the indent for a line where `is_scope_line` is true for the first line or (with
    /// `each_line`) a line following a forced break. With `hanging`, non-scope lines are indented.
    pub fn lineIndent(amount: f32, is_scope_line: bool): f32 {
        return if (is_scope_line != _.hanging) amount else 0.0;
    }

    /// Returns the indent of the first line of the layout.
    pub fn indentForFirstLine(amount: f32): f32 {
        return _.lineIndent(amount, true);
    }

    /// Returns the indent of a line following a forced line break.
    pub fn indentFollowingForcedLineBreak(amount: f32): f32 {
        return _.lineIndent(amount, _.each_line);
    }

    /// Returns the indent of a continuation line after a soft wrap break.
    pub fn indentFollowingSoftWrapBreak(amount: f32): f32 {
        return _.lineIndent(amount, false);
    }
}

/// Vertical alignment of a span (a styled range of text) or an `InlineBox` within its line.
/// Mirrors the CSS `vertical-align` property.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum VerticalAlign {
    /// Align the baseline of the box with the baseline of the parent span (`vertical-align: baseline`).
    Baseline,
    /// Align the top of the box (and its descendants) with the top of the line box (`vertical-align: top`).
    Top,
    /// Align the vertical midpoint of the box with the parent baseline plus half x-height (`vertical-align: middle`).
    Middle,
    /// Align the bottom of the box (and its descendants) with the bottom of the line box (`vertical-align: bottom`).
    Bottom,
    /// Align the top of the box with the top of the parent's content area (`vertical-align: text-top`).
    TextTop,
    /// Align the bottom of the box with the bottom of the parent's content area (`vertical-align: text-bottom`).
    TextBottom,
    /// Lower the box to the proper position for subscripts of the parent span (`vertical-align: sub`).
    Sub,
    /// Raise the box to the proper position for superscripts of the parent span (`vertical-align: super`).
    Super,
    /// Raise the baseline of the box by the given distance in layout units (negative values lower it).
    Offset: f32,

    /// Returns the default vertical alignment (`Baseline`).
    pub static fn default(): VerticalAlign {
        return .Baseline;
    }

    /// Returns `true` if this alignment is line-relative (`Top` or `Bottom`).
    pub fn isLineRelative(): bool {
        return switch (_) {
            .Top, .Bottom => true,
            else => false,
        };
    }
}

/// Concrete brush representing the color and optional user tag of glyphs or decorations.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct TextBrush {
    /// Packed 32-bit RGBA color value (default opaque black `0x000000FF`).
    rgba: u32 = 0x000000FF;
    /// Caller-defined user identifier associated with this brush.
    user_id: u64 = 0;

    /// Returns the default opaque black brush with `user_id = 0`.
    pub static fn default(): TextBrush {
        return TextBrush{ rgba: 0x000000FF, user_id: 0 };
    }

    /// Creates a brush with the given packed RGBA color and `user_id = 0`.
    pub static fn fromRgba(rgba: u32): TextBrush {
        return TextBrush{ rgba: rgba, user_id: 0 };
    }

    /// Creates a brush with both a packed RGBA color and a caller-defined `user_id`.
    pub static fn withUserId(rgba: u32, user_id: u64): TextBrush {
        return TextBrush{ rgba: rgba, user_id: user_id };
    }

    /// Returns `true` if both `rgba` and `user_id` match `other`.
    pub fn eql(other: TextBrush): bool {
        return _.rgba == other.rgba && _.user_id == other.user_id;
    }
}

/// Unresolved text styling properties applied to a span or default layout style.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct TextStyle {
    /// CSS `font-family` fallback stack.
    font_stack: FontStack = FontStack.default();
    /// Font size in layout units (default `16.0`).
    font_size: f32 = 16.0;
    /// Font weight.
    font_weight: FontWeight = FontWeight.NORMAL;
    /// Font style (normal, italic, oblique).
    font_style: FontStyle = .Normal;
    /// Font width / stretch.
    font_width: FontWidth = FontWidth.NORMAL;
    /// Line height specification.
    line_height: LineHeight = LineHeight{ MetricsRelative: 1.0 };
    /// Extra spacing between letters in layout units.
    letter_spacing: f32 = 0.0;
    /// Extra spacing between words in layout units.
    word_spacing: f32 = 0.0;
    /// Control over "emergency" line-breaking.
    overflow_wrap: OverflowWrap = .Normal;
    /// Control over where words can wrap.
    word_break: WordBreak = .Normal;
    /// Whitespace collapsing and hanging behavior.
    white_space_collapse: WhiteSpaceCollapse = .Collapse;
    /// Control over non-"emergency" line-breaking.
    text_wrap_mode: TextWrapMode = .Wrap;
    /// Whether underline decoration is enabled.
    underline: bool = false;
    /// Whether strikethrough decoration is enabled.
    strikethrough: bool = false;
    /// Brush for rendering text.
    brush: TextBrush = TextBrush.default();

    /// Returns the default text style (`sans-serif`, `16.0`, normal weight/style/width).
    pub static fn default(): TextStyle {
        return TextStyle{};
    }
}

/// Positioning kind of an [`InlineBox`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum InlineBoxKind {
    /// Positioned inline with surrounding text flow (CSS atomic inline).
    InPlace,
    /// Positioned by custom caller layout logic.
    Custom,
}

/// A box to be laid out inline with text.
///
/// Such boxes take up space in the layout and flow in line with text. They correspond to
/// atomic inlines in CSS, and take part in line breaking and selection.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct InlineBox {
    /// An identifier of your choosing, copied to `PositionedInlineBox.id`.
    id: u64 = 0;
    /// The byte offset into the underlying text string at which the box is placed.
    index: usize = 0;
    /// The width of the box in pixels.
    width: f32 = 0.0;
    /// The height of the box in pixels.
    height: f32 = 0.0;
    /// Whether the box flows in-place or uses custom positioning.
    kind: InlineBoxKind = .InPlace;
    /// Vertical alignment of the box within its line, relative to the enclosing style span.
    vertical_align: VerticalAlign = .Baseline;
}
