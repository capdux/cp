// Pure CP style and property definitions for parley text layout engine.
// Aligned with crates.io:parley 0.11.0.

pub enum GenericFamily {
    Serif,
    SansSerif,
    Monospace,
    Cursive,
    Fantasy,
    SystemUi,
    Emoji,
}

pub enum FontFamily {
    Named: string,
    Generic: GenericFamily,

    pub static fn named(family_name: string): FontFamily {
        return FontFamily{ Named: family_name };
    }

    pub static fn generic(g: GenericFamily): FontFamily {
        return FontFamily{ Generic: g };
    }
}

pub const MAX_FONT_STACK_FAMILIES: usize = 8;

pub struct FontStack {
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
    len: usize = 1;

    pub static fn default(): FontStack {
        return FontStack{};
    }

    pub static fn fromGeneric(g: GenericFamily): FontStack {
        let s = FontStack{};
        s.families[0] = FontFamily{ Generic: g };
        s.len = 1;
        return s;
    }

    pub static fn fromNamed(name: string): FontStack {
        let s = FontStack{};
        s.families[0] = FontFamily{ Named: name };
        s.len = 1;
        return s;
    }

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

    pub fn push(*_, fam: FontFamily) {
        if (_.len < MAX_FONT_STACK_FAMILIES) {
            _.families[_.len] = fam;
            _.len += 1;
        }
    }

    pub fn slice(): []const FontFamily {
        return _.families[0.._.len];
    }
}

pub struct FontWeight {
    value: f32 = 400.0;

    pub const THIN: FontWeight = FontWeight{ value: 100.0 };
    pub const EXTRA_LIGHT: FontWeight = FontWeight{ value: 200.0 };
    pub const LIGHT: FontWeight = FontWeight{ value: 300.0 };
    pub const NORMAL: FontWeight = FontWeight{ value: 400.0 };
    pub const MEDIUM: FontWeight = FontWeight{ value: 500.0 };
    pub const SEMI_BOLD: FontWeight = FontWeight{ value: 600.0 };
    pub const BOLD: FontWeight = FontWeight{ value: 700.0 };
    pub const EXTRA_BOLD: FontWeight = FontWeight{ value: 800.0 };
    pub const BLACK: FontWeight = FontWeight{ value: 900.0 };

    pub static fn new(w: f32): FontWeight {
        let v = w;
        if (v < 1.0) v = 1.0;
        if (v > 1000.0) v = 1000.0;
        return FontWeight{ value: v };
    }

    pub fn isBold(): bool {
        return _.value >= 600.0;
    }
}

pub enum FontStyle {
    Normal,
    Italic,
    Oblique: f32,

    pub static fn normal(): FontStyle {
        return .Normal;
    }

    pub static fn italic(): FontStyle {
        return .Italic;
    }

    pub static fn oblique(degrees: f32): FontStyle {
        return FontStyle{ Oblique: degrees };
    }

    pub fn isSlanted(): bool {
        return switch (_) {
            .Normal => false,
            .Italic => true,
            .Oblique => |deg| deg != 0.0,
        };
    }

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

pub struct FontWidth {
    ratio: f32 = 1.0;

    pub const ULTRA_CONDENSED: FontWidth = FontWidth{ ratio: 0.5 };
    pub const EXTRA_CONDENSED: FontWidth = FontWidth{ ratio: 0.625 };
    pub const CONDENSED: FontWidth = FontWidth{ ratio: 0.75 };
    pub const SEMI_CONDENSED: FontWidth = FontWidth{ ratio: 0.875 };
    pub const NORMAL: FontWidth = FontWidth{ ratio: 1.0 };
    pub const SEMI_EXPANDED: FontWidth = FontWidth{ ratio: 1.125 };
    pub const EXPANDED: FontWidth = FontWidth{ ratio: 1.25 };
    pub const EXTRA_EXPANDED: FontWidth = FontWidth{ ratio: 1.5 };
    pub const ULTRA_EXPANDED: FontWidth = FontWidth{ ratio: 2.0 };

    pub static fn fromRatio(r: f32): FontWidth {
        let v = r;
        if (v < 0.25) v = 0.25;
        if (v > 4.0) v = 4.0;
        return FontWidth{ ratio: v };
    }
}

pub enum LineHeight {
    FontSizeRelative: f32,
    Absolute: f32,
    MetricsRelative: f32,

    pub static fn fontSizeRelative(factor: f32): LineHeight {
        return LineHeight{ FontSizeRelative: factor };
    }

    pub static fn absolute(px: f32): LineHeight {
        return LineHeight{ Absolute: px };
    }

    pub static fn metricsRelative(factor: f32): LineHeight {
        return LineHeight{ MetricsRelative: factor };
    }

    pub fn resolve(font_size: f32, metrics_line_height: f32): f32 {
        return switch (_) {
            .FontSizeRelative => |factor| font_size * factor,
            .Absolute => |px| px,
            .MetricsRelative => |factor| metrics_line_height * factor,
        };
    }
}

pub enum OverflowWrap {
    Normal,
    Anywhere,
    BreakWord,
}

pub enum WordBreak {
    Normal,
    BreakAll,
    KeepAll,
}

pub enum WhiteSpaceCollapse {
    Collapse,
    Preserve,
    PreserveBreaks,
}

pub enum TextWrapMode {
    Wrap,
    NoWrap,
}

pub enum BaseDirection {
    Ltr,
    Rtl,
    Auto,
}

pub enum Alignment {
    Start,
    End,
    Left,
    Right,
    Center,
    Justify,
}

pub struct AlignmentOptions {
    align_when_overflowing: bool = true;

    pub static fn default(): AlignmentOptions {
        return AlignmentOptions{ align_when_overflowing: true };
    }
}

pub struct IndentOptions {
    each_line: bool = false;
    hanging: bool = false;

    pub static fn default(): IndentOptions {
        return IndentOptions{ each_line: false, hanging: false };
    }
}

pub enum VerticalAlign {
    Baseline,
    Top,
    Middle,
    Bottom,
    TextTop,
    TextBottom,
    Sub,
    Super,
    Offset: f32,

    pub static fn default(): VerticalAlign {
        return .Baseline;
    }
}

pub struct TextBrush {
    rgba: u32 = 0x000000FF;
    user_id: u64 = 0;

    pub static fn default(): TextBrush {
        return TextBrush{ rgba: 0x000000FF, user_id: 0 };
    }

    pub static fn fromRgba(rgba: u32): TextBrush {
        return TextBrush{ rgba: rgba, user_id: 0 };
    }

    pub static fn withUserId(rgba: u32, user_id: u64): TextBrush {
        return TextBrush{ rgba: rgba, user_id: user_id };
    }

    pub fn eql(other: TextBrush): bool {
        return _.rgba == other.rgba && _.user_id == other.user_id;
    }
}

pub struct TextStyle {
    font_stack: FontStack = FontStack.default();
    font_size: f32 = 16.0;
    font_weight: FontWeight = FontWeight.NORMAL;
    font_style: FontStyle = .Normal;
    font_width: FontWidth = FontWidth.NORMAL;
    line_height: LineHeight = LineHeight{ MetricsRelative: 1.0 };
    letter_spacing: f32 = 0.0;
    word_spacing: f32 = 0.0;
    overflow_wrap: OverflowWrap = .Normal;
    word_break: WordBreak = .Normal;
    white_space_collapse: WhiteSpaceCollapse = .Collapse;
    text_wrap_mode: TextWrapMode = .Wrap;
    underline: bool = false;
    strikethrough: bool = false;
    brush: TextBrush = TextBrush.default();

    pub static fn default(): TextStyle {
        return TextStyle{};
    }
}

pub enum InlineBoxKind {
    InPlace,
    Custom,
}

pub struct InlineBox {
    id: u64 = 0;
    index: usize = 0;
    width: f32 = 0.0;
    height: f32 = 0.0;
    kind: InlineBoxKind = .InPlace;
    vertical_align: VerticalAlign = .Baseline;
}
