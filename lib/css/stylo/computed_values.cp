// lib/css/stylo/computed_values.cp
// Servo Stylo-inspired Inherited/Reset ComputedValues, Relative Unit Resolution & Logical Properties
// Zero external dependencies, Pure CP

import { CssWideKeyword, parseCssWideKeyword } from "./rule_tree.cp";

// ============================================================================
// Core Enums & Value Primitives
// ============================================================================

pub enum Direction: u8 {
    Ltr = 0,
    Rtl = 1,
}

pub enum WritingMode: u8 {
    HorizontalTb = 0,
    VerticalRl = 1,
    VerticalLr = 2,
}

pub enum PhysicalSide: u8 {
    Top = 0,
    Right = 1,
    Bottom = 2,
    Left = 3,
}

pub enum LogicalSide: u8 {
    BlockStart = 0,
    BlockEnd = 1,
    InlineStart = 2,
    InlineEnd = 3,
}

pub enum DisplayKind: u8 {
    Inline = 0,
    Block = 1,
    InlineBlock = 2,
    Flex = 3,
    InlineFlex = 4,
    Grid = 5,
    InlineGrid = 6,
    Table = 7,
    TableRow = 8,
    TableCell = 9,
    ListItem = 10,
    Contents = 11,
    None = 12,
}

pub enum PositionKind: u8 {
    Static = 0,
    Relative = 1,
    Absolute = 2,
    Fixed = 3,
    Sticky = 4,
}

pub enum BoxSizingKind: u8 {
    ContentBox = 0,
    BorderBox = 1,
}

pub enum VisibilityKind: u8 {
    Visible = 0,
    Hidden = 1,
    Collapse = 2,
}

pub enum OverflowKind: u8 {
    Visible = 0,
    Hidden = 1,
    Scroll = 2,
    Auto = 3,
    Clip = 4,
}

pub enum FloatKind: u8 {
    None = 0,
    Left = 1,
    Right = 2,
}

pub enum ClearKind: u8 {
    None = 0,
    Left = 1,
    Right = 2,
    Both = 3,
}

pub enum FontStyleKind: u8 {
    Normal = 0,
    Italic = 1,
    Oblique = 2,
}

pub enum TextAlignKind: u8 {
    Start = 0,
    End = 1,
    Left = 2,
    Right = 3,
    Center = 4,
    Justify = 5,
}

pub enum WhiteSpaceKind: u8 {
    Normal = 0,
    NoWrap = 1,
    Pre = 2,
    PreWrap = 3,
    PreLine = 4,
}

pub enum BorderCollapseKind: u8 {
    Separate = 0,
    Collapse = 1,
}

pub enum TableLayoutKind: u8 {
    Auto = 0,
    Fixed = 1,
}

pub enum CaptionSideKind: u8 {
    Top = 0,
    Bottom = 1,
}

pub enum ListStyleTypeKind: u8 {
    Disc = 0,
    Circle = 1,
    Square = 2,
    Decimal = 3,
    None = 4,
    LowerAlpha = 5,
    UpperAlpha = 6,
    LowerRoman = 7,
    UpperRoman = 8,
    DecimalLeadingZero = 9,
}

pub enum TextTransformKind: u8 {
    None = 0,
    Capitalize = 1,
    Uppercase = 2,
    Lowercase = 3,
}

pub enum UnicodeBidiKind: u8 {
    Normal = 0,
    Embed = 1,
    Isolate = 2,
    BidiOverride = 3,
    IsolateOverride = 4,
    Plaintext = 5,
}

pub enum VerticalAlignKind: u8 {
    Baseline = 0,
    Sub = 1,
    Super = 2,
    Top = 3,
    TextTop = 4,
    Middle = 5,
    Bottom = 6,
    TextBottom = 7,
    Length = 8,
}

pub const TEXT_DECORATION_NONE: u8 = 0;
pub const TEXT_DECORATION_UNDERLINE: u8 = 1;
pub const TEXT_DECORATION_OVERLINE: u8 = 2;
pub const TEXT_DECORATION_LINE_THROUGH: u8 = 4;

pub enum TextDecorationStyleKind: u8 {
    Solid = 0,
    Double = 1,
    Dotted = 2,
    Dashed = 3,
    Wavy = 4,
}

pub enum WordBreakKind: u8 {
    Normal = 0,
    BreakAll = 1,
    KeepAll = 2,
    BreakWord = 3,
}

pub enum OverflowWrapKind: u8 {
    Normal = 0,
    BreakWord = 1,
    Anywhere = 2,
}

pub enum TextOverflowKind: u8 {
    Clip = 0,
    Ellipsis = 1,
}

pub enum MixBlendModeKind: u8 {
    Normal = 0,
    Multiply = 1,
    Screen = 2,
    Overlay = 3,
    Darken = 4,
    Lighten = 5,
    ColorDodge = 6,
    ColorBurn = 7,
    HardLight = 8,
    SoftLight = 9,
    Difference = 10,
    Exclusion = 11,
    Hue = 12,
    Saturation = 13,
    Color = 14,
    Luminosity = 15,
}

pub enum IsolationKind: u8 {
    Auto = 0,
    Isolate = 1,
}

pub enum CursorKind: u8 {
    Auto = 0,
    Default = 1,
    None = 2,
    Pointer = 3,
    Text = 4,
    Move = 5,
    Wait = 6,
    Progress = 7,
    Crosshair = 8,
    NotAllowed = 9,
    Grab = 10,
    Grabbing = 11,
    Help = 12,
    ZoomIn = 13,
    ZoomOut = 14,
    Resize = 15,
}

pub enum ScrollbarWidthKind: u8 {
    Auto = 0,
    Thin = 1,
    None = 2,
}

pub enum GridAutoFlowKind: u8 {
    Row = 0,
    Column = 1,
    RowDense = 2,
    ColumnDense = 3,
}

pub enum ContentKind: u8 {
    Normal = 0,
    None = 1,
    String = 2,
}

pub enum ListStylePositionKind: u8 {
    Outside = 0,
    Inside = 1,
}

pub enum FlexDirectionKind: u8 {
    Row = 0,
    RowReverse = 1,
    Column = 2,
    ColumnReverse = 3,
}

pub enum FlexWrapKind: u8 {
    NoWrap = 0,
    Wrap = 1,
    WrapReverse = 2,
}

pub enum AlignKind: u8 {
    Auto = 0,
    Stretch = 1,
    FlexStart = 2,
    FlexEnd = 3,
    Center = 4,
    Baseline = 5,
    SpaceBetween = 6,
    SpaceAround = 7,
    SpaceEvenly = 8,
}

pub enum BorderStyleKind: u8 {
    None = 0,
    Solid = 1,
    Dashed = 2,
    Dotted = 3,
    Double = 4,
    Hidden = 5,
}

pub enum LengthKind: u8 {
    Auto = 0,
    Px = 1,
    Percent = 2,
}

pub struct DimValue {
    kind: LengthKind = .Auto,
    value: f32 = 0.0,

    static fn autoVal(): DimValue {
        return DimValue{ kind: .Auto, value: 0.0 }
    }

    static fn px(v: f32): DimValue {
        return DimValue{ kind: .Px, value: v }
    }

    static fn percent(v: f32): DimValue {
        return DimValue{ kind: .Percent, value: v }
    }

    fn isAuto(): bool {
        return _.kind == .Auto;
    }
}

pub struct RgbaColor {
    r: u8 = 0,
    g: u8 = 0,
    b: u8 = 0,
    a: u8 = 255,

    static fn rgba(r: u8, g: u8, b: u8, a: u8): RgbaColor {
        return RgbaColor{ r: r, g: g, b: b, a: a }
    }

    static fn transparent(): RgbaColor {
        return RgbaColor{ r: 0, g: 0, b: 0, a: 0 }
    }

    static fn black(): RgbaColor {
        return RgbaColor{ r: 0, g: 0, b: 0, a: 255 }
    }

    fn eql(other: RgbaColor): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b && _.a == other.a;
    }
}

// ============================================================================
// Inherited Structs (Stylo Logical Groupings)
// ============================================================================

pub struct InheritedFont {
    font_size_px: f32 = 16.0,
    font_weight: u16 = 400,
    font_style: FontStyleKind = .Normal,
    line_height_px: f32 = 19.2,
    line_height_is_normal: bool = true,
}

pub struct InheritedText {
    color: RgbaColor = RgbaColor{ r: 0, g: 0, b: 0, a: 255 },
    text_align: TextAlignKind = .Start,
    white_space: WhiteSpaceKind = .Normal,
    letter_spacing_px: f32 = 0.0,
    word_spacing_px: f32 = 0.0,
    text_indent_px: f32 = 0.0,
}

pub struct InheritedBox {
    visibility: VisibilityKind = .Visible,
    direction: Direction = .Ltr,
    writing_mode: WritingMode = .HorizontalTb,
}

pub struct InheritedTable {
    border_collapse: BorderCollapseKind = .Separate,
    border_spacing_h_px: f32 = 0.0,
    border_spacing_v_px: f32 = 0.0,
    caption_side: CaptionSideKind = .Top,
    empty_cells_show: bool = true,
}

pub struct InheritedList {
    list_style_type: ListStyleTypeKind = .Disc,
    list_style_position: ListStylePositionKind = .Outside,
}

// ============================================================================
// Reset Structs (Stylo Logical Groupings)
// ============================================================================

pub struct BoxStyle {
    display: DisplayKind = .Inline,
    box_sizing: BoxSizingKind = .ContentBox,
    overflow_x: OverflowKind = .Visible,
    overflow_y: OverflowKind = .Visible,
    float_mode: FloatKind = .None,
    clear_mode: ClearKind = .None,
    table_layout: TableLayoutKind = .Auto,
    width: DimValue = DimValue{},
    height: DimValue = DimValue{},
    min_width: DimValue = DimValue{},
    min_height: DimValue = DimValue{},
    max_width: DimValue = DimValue{},
    max_height: DimValue = DimValue{},
}

pub struct PositionStyle {
    position: PositionKind = .Static,
    top: DimValue = DimValue{},
    right: DimValue = DimValue{},
    bottom: DimValue = DimValue{},
    left: DimValue = DimValue{},
    z_index: i32 = 0,
    z_index_auto: bool = true,
}

pub struct FlexGridStyle {
    flex_direction: FlexDirectionKind = .Row,
    flex_wrap: FlexWrapKind = .NoWrap,
    justify_content: AlignKind = .FlexStart,
    align_items: AlignKind = .Stretch,
    align_self: AlignKind = .Auto,
    flex_grow: f32 = 0.0,
    flex_shrink: f32 = 1.0,
    flex_basis: DimValue = DimValue{},
    order: i32 = 0,
    row_gap_px: f32 = 0.0,
    column_gap_px: f32 = 0.0,
    grid_auto_flow_column: bool = false,
}

pub struct MarginPaddingBorder {
    margin_top: DimValue = DimValue{ kind: .Px, value: 0.0 },
    margin_right: DimValue = DimValue{ kind: .Px, value: 0.0 },
    margin_bottom: DimValue = DimValue{ kind: .Px, value: 0.0 },
    margin_left: DimValue = DimValue{ kind: .Px, value: 0.0 },
    padding_top_px: f32 = 0.0,
    padding_right_px: f32 = 0.0,
    padding_bottom_px: f32 = 0.0,
    padding_left_px: f32 = 0.0,
    border_top_width_px: f32 = 0.0,
    border_right_width_px: f32 = 0.0,
    border_bottom_width_px: f32 = 0.0,
    border_left_width_px: f32 = 0.0,
    border_top_style: BorderStyleKind = .None,
    border_right_style: BorderStyleKind = .None,
    border_bottom_style: BorderStyleKind = .None,
    border_left_style: BorderStyleKind = .None,
    border_top_color: RgbaColor = RgbaColor{ r: 0, g: 0, b: 0, a: 255 },
    border_right_color: RgbaColor = RgbaColor{ r: 0, g: 0, b: 0, a: 255 },
    border_bottom_color: RgbaColor = RgbaColor{ r: 0, g: 0, b: 0, a: 255 },
    border_left_color: RgbaColor = RgbaColor{ r: 0, g: 0, b: 0, a: 255 },
    border_radius_px: f32 = 0.0,
}

pub struct BackgroundEffects {
    background_color: RgbaColor = RgbaColor{ r: 0, g: 0, b: 0, a: 0 },
    opacity: f32 = 1.0,
}

pub struct TextExtra {
    text_transform: TextTransformKind = .None,
    unicode_bidi: UnicodeBidiKind = .Normal,
    vertical_align: VerticalAlignKind = .Baseline,
    vertical_align_px: f32 = 0.0,
    text_decoration_line: u8 = TEXT_DECORATION_NONE,
    text_decoration_style: TextDecorationStyleKind = .Solid,
    text_decoration_color: RgbaColor = RgbaColor{ r: 0, g: 0, b: 0, a: 255 },
    word_break: WordBreakKind = .Normal,
    overflow_wrap: OverflowWrapKind = .Normal,
    letter_spacing_px: f32 = 0.0,
    word_spacing_px: f32 = 0.0,
    text_indent_px: f32 = 0.0,
    text_overflow: TextOverflowKind = .Clip,
}

pub struct VisualEffects {
    mix_blend_mode: MixBlendModeKind = .Normal,
    isolation: IsolationKind = .Auto,
    has_filter_effect: bool = false,
    establishes_filter_containing_block: bool = false,
    has_clip_path: bool = false,
    has_mask: bool = false,
    transform_matrix: [6]f32 = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0],
    has_transform: bool = false,
    establishes_transform_containing_block: bool = false,
    box_shadow_count: u8 = 0,
    box_shadow_blur: f32 = 0.0,
    outline_width_px: f32 = 0.0,
    outline_style: BorderStyleKind = .None,
    outline_color: RgbaColor = RgbaColor{ r: 0, g: 0, b: 0, a: 255 },
    outline_offset_px: f32 = 0.0,
    pointer_events_none: bool = false,
    cursor_kind: CursorKind = .Auto,
}

pub struct ContainmentStyle {
    aspect_ratio: f32? = null,
    contain_layout: bool = false,
    contain_paint: bool = false,
    contain_size: bool = false,
    contain_style: bool = false,
    will_change_containment: bool = false,
    will_change_position: bool = false,
    will_change_stacking_context: bool = false,
    scrollbar_width: ScrollbarWidthKind = .Auto,
    scrollbar_gutter_stable: bool = false,
}

pub struct GridExtra {
    grid_template_columns_raw: []const u8 = "",
    grid_template_rows_raw: []const u8 = "",
    grid_auto_flow: GridAutoFlowKind = .Row,
}

const EMPTY_CONTENT_BUF: [64]u8 = [@as(u8, 0); 64];

pub struct GeneratedContentStyle {
    content_kind: ContentKind = .Normal,
    content_buf: [64]u8 = EMPTY_CONTENT_BUF,
    content_len: u8 = 0,
    counter_reset_raw: []const u8 = "",
    counter_increment_raw: []const u8 = "",

    fn contentStr(): []const u8 {
        return _.content_buf[0..@as(usize, _.content_len)];
    }

    fn setContentStr(*_, s: []const u8) {
        const n: usize = if (s.len > 64) 64 else s.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            _.content_buf[i] = s[i];
        }
        _.content_len = @as(u8, @intCast(n));
    }
}

// ============================================================================
// StyleContext, Unit Resolution & Logical Side Mapping
// ============================================================================

pub struct StyleContext {
    root_font_size: f32 = 16.0,
    parent_font_size: f32 = 16.0,
    viewport_w: f32 = 1280.0,
    viewport_h: f32 = 720.0,
    container_w: f32 = 1280.0,
    container_h: f32 = 720.0,
}

pub fn mapLogicalSide(side: LogicalSide, dir: Direction, wm: WritingMode): PhysicalSide {
    if (wm == .HorizontalTb) {
        if (side == .BlockStart) return .Top;
        if (side == .BlockEnd) return .Bottom;
        if (side == .InlineStart) {
            if (dir == .Rtl) return .Right;
            return .Left;
        }
        if (dir == .Rtl) return .Left;
        return .Right;
    }
    if (wm == .VerticalRl) {
        if (side == .BlockStart) return .Right;
        if (side == .BlockEnd) return .Left;
        if (side == .InlineStart) {
            if (dir == .Rtl) return .Bottom;
            return .Top;
        }
        if (dir == .Rtl) return .Top;
        return .Bottom;
    }
    // VerticalLr
    if (side == .BlockStart) return .Left;
    if (side == .BlockEnd) return .Right;
    if (side == .InlineStart) {
        if (dir == .Rtl) return .Bottom;
        return .Top;
    }
    if (dir == .Rtl) return .Top;
    return .Bottom;
}

// ============================================================================
// Internal Parsing Helpers (prefixed cv_ to avoid symbol collisions)
// ============================================================================

fn cv_isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

fn cv_trim(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && cv_isSpace(s[start])) : (start += 1) {}
    while (end > start && cv_isSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn cv_eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

fn cv_parseNumberPrefix(s: []const u8, consumed_len: *usize): f32? {
    const n = s.len;
    if (n == 0) return null;
    let i: usize = 0;
    let neg = false;
    if (s[i] == '-') {
        neg = true;
        i += 1;
    } else if (s[i] == '+') {
        i += 1;
    }

    let has_digit = false;
    let int_part: f64 = 0.0;
    while (i < n && s[i] >= '0' && s[i] <= '9') : (i += 1) {
        has_digit = true;
        int_part = int_part * 10.0 + @as(f64, @floatFromInt(s[i] - '0'));
    }

    let frac_part: f64 = 0.0;
    let frac_scale: f64 = 0.1;
    if (i < n && s[i] == '.') {
        i += 1;
        while (i < n && s[i] >= '0' && s[i] <= '9') : (i += 1) {
            has_digit = true;
            frac_part += @as(f64, @floatFromInt(s[i] - '0')) * frac_scale;
            frac_scale *= 0.1;
        }
    }

    if (!has_digit) return null;
    consumed_len.* = i;
    let res = int_part + frac_part;
    if (neg) res = -res;
    const out: f32 = @floatCast(res);
    return out;
}

fn cv_parseF32(raw: []const u8): f32? {
    const t = cv_trim(raw);
    let used: usize = 0;
    const v = cv_parseNumberPrefix(t, &used);
    if (v == null || used != t.len) return null;
    return v;
}

fn cv_parseI32(raw: []const u8): i32? {
    const v = cv_parseF32(raw);
    if (f := v) {
        const iv = @as(i32, @intFromFloat(f));
        return iv;
    }
    return null;
}

fn cv_startsWithIgnoreCase(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return cv_eqlIgnoreCase(s[0..prefix.len], prefix);
}

fn cv_findMatchingParen(s: []const u8, open_pos: usize): usize {
    let depth: i32 = 0;
    let i = open_pos;
    while (i < s.len) : (i += 1) {
        if (s[i] == '(') {
            depth += 1;
        } else if (s[i] == ')') {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return s.len;
}

fn cv_resolveSimpleUnitPx(
    num: f32,
    unit: []const u8,
    ctx: *const StyleContext,
    font_size_px: f32,
    percent_basis_px: f32,
    allow_unitless: bool,
): f32? {
    if (unit.len == 0) {
        if (allow_unitless || num == 0.0) return num;
        return null;
    }
    if (unit.len == 1 && unit[0] == '%') {
        return num * percent_basis_px / 100.0;
    }
    if (cv_eqlIgnoreCase(unit, "px")) return num;
    if (cv_eqlIgnoreCase(unit, "em")) return num * font_size_px;
    if (cv_eqlIgnoreCase(unit, "rem")) return num * ctx.root_font_size;
    if (cv_eqlIgnoreCase(unit, "vw")) return num * ctx.viewport_w / 100.0;
    if (cv_eqlIgnoreCase(unit, "vh")) return num * ctx.viewport_h / 100.0;
    if (cv_eqlIgnoreCase(unit, "vmin")) {
        const m: f32 = if (ctx.viewport_w < ctx.viewport_h) ctx.viewport_w else ctx.viewport_h;
        return num * m / 100.0;
    }
    if (cv_eqlIgnoreCase(unit, "vmax")) {
        const m: f32 = if (ctx.viewport_w > ctx.viewport_h) ctx.viewport_w else ctx.viewport_h;
        return num * m / 100.0;
    }
    if (cv_eqlIgnoreCase(unit, "ch") || cv_eqlIgnoreCase(unit, "ex")) return num * font_size_px * 0.5;
    if (cv_eqlIgnoreCase(unit, "pt")) return num * (96.0 / 72.0);
    if (cv_eqlIgnoreCase(unit, "pc")) return num * 16.0;
    if (cv_eqlIgnoreCase(unit, "in")) return num * 96.0;
    if (cv_eqlIgnoreCase(unit, "cm")) return num * (96.0 / 2.54);
    if (cv_eqlIgnoreCase(unit, "mm")) return num * (96.0 / 25.4);
    if (cv_eqlIgnoreCase(unit, "cqw")) return num * ctx.container_w / 100.0;
    if (cv_eqlIgnoreCase(unit, "cqh")) return num * ctx.container_h / 100.0;
    return null;
}

struct CvMathParser {
    src: []const u8,
    pos: usize,
    ctx: *const StyleContext,
    font_size_px: f32,
    percent_basis_px: f32,
    depth: u8,

    fn skipWs(*_) {
        while (_.pos < _.src.len && cv_isSpace(_.src[_.pos])) : (_.pos += 1) {}
    }

    fn parseExpr(*_): f32? {
        const first_opt = _.parseTerm();
        if (first_opt == null) return null;
        let acc = first_opt.?;
        while (true) {
            _.skipWs();
            if (_.pos >= _.src.len) break;
            const ch = _.src[_.pos];
            if (ch != '+' && ch != '-') break;
            _.pos += 1;
            const rhs_opt = _.parseTerm();
            if (rhs_opt == null) return null;
            if (ch == '+') {
                acc += rhs_opt.?;
            } else {
                acc -= rhs_opt.?;
            }
        }
        return acc;
    }

    fn parseTerm(*_): f32? {
        const first_opt = _.parseFactor();
        if (first_opt == null) return null;
        let acc = first_opt.?;
        while (true) {
            _.skipWs();
            if (_.pos >= _.src.len) break;
            const ch = _.src[_.pos];
            if (ch != '*' && ch != '/') break;
            _.pos += 1;
            const rhs_opt = _.parseFactor();
            if (rhs_opt == null) return null;
            const rhs = rhs_opt.?;
            if (ch == '*') {
                acc *= rhs;
            } else {
                if (rhs == 0.0) return null;
                acc /= rhs;
            }
        }
        return acc;
    }

    fn parseFactor(*_): f32? {
        _.skipWs();
        if (_.pos >= _.src.len || _.depth >= 16) return null;

        // Unary +/-
        if (_.src[_.pos] == '+') {
            _.pos += 1;
            return _.parseFactor();
        }
        if (_.src[_.pos] == '-') {
            // Only treat as unary operator if followed by '(' or letter (function) or space;
            // if followed by digit or '.', let number parser consume negative number directly.
            if (_.pos + 1 < _.src.len) {
                const nxt = _.src[_.pos + 1];
                if (!(nxt >= '0' && nxt <= '9') && nxt != '.') {
                    _.pos += 1;
                    const v_opt = _.parseFactor();
                    if (v := v_opt) return -v;
                    return null;
                }
            }
        }

        // Parenthesized expression
        if (_.src[_.pos] == '(') {
            _.pos += 1;
            _.depth += 1;
            const inner_opt = _.parseExpr();
            _.depth -= 1;
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ')') return null;
            _.pos += 1;
            return inner_opt;
        }

        // Nested math functions: calc(...), min(...), max(...), clamp(...)
        const rem = _.src[_.pos..];
        if (cv_startsWithIgnoreCase(rem, "calc(")) {
            _.pos += 5;
            _.depth += 1;
            const inner_opt = _.parseExpr();
            _.depth -= 1;
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ')') return null;
            _.pos += 1;
            return inner_opt;
        }
        if (cv_startsWithIgnoreCase(rem, "min(")) {
            return _.parseVariadicFunc(4, 0);
        }
        if (cv_startsWithIgnoreCase(rem, "max(")) {
            return _.parseVariadicFunc(4, 1);
        }
        if (cv_startsWithIgnoreCase(rem, "clamp(")) {
            return _.parseClampFunc(6);
        }

        // Number + optional unit (px, %, em, rem, vw, vh, vmin, vmax, etc.)
        let used: usize = 0;
        const num_opt = cv_parseNumberPrefix(rem, &used);
        if (num := num_opt) {
            _.pos += used;
            const u_start = _.pos;
            if (_.pos < _.src.len && _.src[_.pos] == '%') {
                _.pos += 1;
            } else {
                while (_.pos < _.src.len) : (_.pos += 1) {
                    const uc = _.src[_.pos];
                    if ((uc >= 'a' && uc <= 'z') || (uc >= 'A' && uc <= 'Z')) {
                        continue;
                    }
                    break;
                }
            }
            const unit = _.src[u_start.._.pos];
            return cv_resolveSimpleUnitPx(num, unit, _.ctx, _.font_size_px, _.percent_basis_px, true);
        }
        return null;
    }

    fn parseVariadicFunc(*_, prefix_len: usize, mode: u8): f32? {
        _.pos += prefix_len;
        _.depth += 1;
        const first_opt = _.parseExpr();
        if (first_opt == null) {
            _.depth -= 1;
            return null;
        }
        let best = first_opt.?;
        while (true) {
            _.skipWs();
            if (_.pos >= _.src.len) {
                _.depth -= 1;
                return null;
            }
            if (_.src[_.pos] == ')') {
                _.pos += 1;
                _.depth -= 1;
                return best;
            }
            if (_.src[_.pos] != ',') {
                _.depth -= 1;
                return null;
            }
            _.pos += 1;
            const next_opt = _.parseExpr();
            if (next_opt == null) {
                _.depth -= 1;
                return null;
            }
            const nv = next_opt.?;
            if (mode == 0) {
                if (nv < best) best = nv;
            } else {
                if (nv > best) best = nv;
            }
        }
    }

    fn parseClampFunc(*_, prefix_len: usize): f32? {
        _.pos += prefix_len;
        _.depth += 1;
        const min_opt = _.parseExpr();
        _.skipWs();
        if (min_opt == null || _.pos >= _.src.len || _.src[_.pos] != ',') {
            _.depth -= 1;
            return null;
        }
        _.pos += 1;
        const val_opt = _.parseExpr();
        _.skipWs();
        if (val_opt == null || _.pos >= _.src.len || _.src[_.pos] != ',') {
            _.depth -= 1;
            return null;
        }
        _.pos += 1;
        const max_opt = _.parseExpr();
        _.skipWs();
        _.depth -= 1;
        if (max_opt == null || _.pos >= _.src.len || _.src[_.pos] != ')') return null;
        _.pos += 1;
        let res = val_opt.?;
        if (res > max_opt.?) res = max_opt.?;
        if (res < min_opt.?) res = min_opt.?;
        return res;
    }
}

/// Evaluate CSS math functions (`calc(...)`, `min(...)`, `max(...)`, `clamp(...)`) into pixels.
/// Supports recursive parentheses, `*`/`/`/`+`/`-` precedence, and mixed units (`px`/`%`/`em`/`rem`/`vw`/`vh`/`vmin`/`vmax`...).
pub fn evalCssMathPx(
    raw: []const u8,
    ctx: *const StyleContext,
    font_size_px: f32,
    percent_basis_px: f32,
): f32? {
    const t = cv_trim(raw);
    if (t.len == 0) return null;
    let parser = CvMathParser{
        src: t,
        pos: 0,
        ctx: ctx,
        font_size_px: font_size_px,
        percent_basis_px: percent_basis_px,
        depth: 0,
    };
    const res_opt = parser.parseExpr();
    if (res_opt == null) return null;
    parser.skipWs();
    if (parser.pos != t.len) return null;
    return res_opt;
}

/// Resolve a CSS length string into pixels using `ctx` and `font_size_px`.
/// Supports px, em, rem, vw, vh, vmin, vmax, ch, pt, pc, in, cm, mm, cqw, cqh, unitless 0,
/// and CSS math functions calc()/min()/max()/clamp().
pub fn resolveLengthPx(raw: []const u8, ctx: *const StyleContext, font_size_px: f32): f32? {
    const t = cv_trim(raw);
    if (t.len == 0) return null;
    if (cv_startsWithIgnoreCase(t, "calc(") ||
        cv_startsWithIgnoreCase(t, "min(") ||
        cv_startsWithIgnoreCase(t, "max(") ||
        cv_startsWithIgnoreCase(t, "clamp("))
    {
        return evalCssMathPx(t, ctx, font_size_px, ctx.container_w);
    }
    let used: usize = 0;
    const num_opt = cv_parseNumberPrefix(t, &used);
    if (num := num_opt) {
        const unit = cv_trim(t[used..]);
        if (unit.len == 1 && unit[0] == '%') return null;
        return cv_resolveSimpleUnitPx(num, unit, ctx, font_size_px, ctx.container_w, false);
    }
    return null;
}

fn cv_parseDimValue(raw: []const u8, ctx: *const StyleContext, font_size_px: f32): DimValue? {
    const t = cv_trim(raw);
    if (t.len == 0) return null;
    if (cv_eqlIgnoreCase(t, "auto") || cv_eqlIgnoreCase(t, "none")) {
        return DimValue.autoVal();
    }
    if (t[t.len - 1] == '%') {
        const pct_opt = cv_parseF32(t[0..t.len - 1]);
        if (p := pct_opt) return DimValue.percent(p);
        return null;
    }
    const px_opt = resolveLengthPx(t, ctx, font_size_px);
    if (px_val := px_opt) return DimValue.px(px_val);
    return null;
}

fn cv_hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn cv_hexByte(hi: u8, lo: u8): u8? {
    const a = cv_hexVal(hi);
    const b = cv_hexVal(lo);
    if (a == null || b == null) return null;
    return (a.? << 4) | b.?;
}

fn cv_clampU8(v: f32): u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    const out = @as(u8, @intFromFloat(v + 0.5));
    return out;
}

fn cv_clampF32(v: f32, lo: f32, hi: f32): f32 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

fn cv_parseAngleDeg(raw: []const u8): f32? {
    const t = cv_trim(raw);
    if (t.len == 0) return null;
    let used: usize = 0;
    const num_opt = cv_parseNumberPrefix(t, &used);
    if (num := num_opt) {
        const unit = cv_trim(t[used..]);
        if (unit.len == 0 || cv_eqlIgnoreCase(unit, "deg")) return num;
        if (cv_eqlIgnoreCase(unit, "rad")) return num * (180.0 / 3.14159265);
        if (cv_eqlIgnoreCase(unit, "grad")) return num * 0.9;
        if (cv_eqlIgnoreCase(unit, "turn")) return num * 360.0;
        return null;
    }
    return null;
}

fn cv_parsePercentOrNumber(raw: []const u8, pct_scale: f32): f32? {
    const t = cv_trim(raw);
    if (t.len == 0) return null;
    if (t[t.len - 1] == '%') {
        if (v := cv_parseF32(t[0..t.len - 1])) {
            return (v / 100.0) * pct_scale;
        }
        return null;
    }
    return cv_parseF32(t);
}

fn cv_parseAlpha(raw: []const u8): f32? {
    const t = cv_trim(raw);
    if (t.len == 0) return null;
    if (t[t.len - 1] == '%') {
        if (v := cv_parseF32(t[0..t.len - 1])) {
            return cv_clampF32(v / 100.0, 0.0, 1.0);
        }
        return null;
    }
    if (v := cv_parseF32(t)) {
        return cv_clampF32(v, 0.0, 1.0);
    }
    return null;
}

fn cv_splitColorArgs(inner: []const u8, out_tokens: *[4][]const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < inner.len && count < 4) {
        while (i < inner.len && (cv_isSpace(inner[i]) || inner[i] == ',' || inner[i] == '/')) : (i += 1) {}
        const start = i;
        while (i < inner.len && !cv_isSpace(inner[i]) && inner[i] != ',' && inner[i] != '/') : (i += 1) {}
        if (i > start) {
            out_tokens[count] = inner[start..i];
            count += 1;
        }
    }
    return count;
}

fn cv_hslChannel(p: f32, q: f32, t_in: f32): f32 {
    let t = t_in;
    if (t < 0.0) t += 1.0;
    if (t > 1.0) t -= 1.0;
    if (t < (1.0 / 6.0)) return p + (q - p) * 6.0 * t;
    if (t < 0.5) return q;
    if (t < (2.0 / 3.0)) return p + (q - p) * ((2.0 / 3.0) - t) * 6.0;
    return p;
}

fn cv_hslToRgb(h_deg: f32, s_in: f32, l_in: f32, a_in: f32): RgbaColor {
    let h = @mod(h_deg, 360.0);
    if (h < 0.0) h += 360.0;
    const h_norm = h / 360.0;
    const s = cv_clampF32(s_in, 0.0, 1.0);
    const l = cv_clampF32(l_in, 0.0, 1.0);
    let r: f32 = l;
    let g: f32 = l;
    let b: f32 = l;
    if (s > 0.0) {
        const q: f32 = if (l < 0.5) l * (1.0 + s) else l + s - l * s;
        const p: f32 = 2.0 * l - q;
        r = cv_hslChannel(p, q, h_norm + (1.0 / 3.0));
        g = cv_hslChannel(p, q, h_norm);
        b = cv_hslChannel(p, q, h_norm - (1.0 / 3.0));
    }
    return RgbaColor.rgba(
        cv_clampU8(r * 255.0),
        cv_clampU8(g * 255.0),
        cv_clampU8(b * 255.0),
        cv_clampU8(cv_clampF32(a_in, 0.0, 1.0) * 255.0),
    );
}

fn cv_linearToSrgb(c: f32): f32 {
    const clamped = cv_clampF32(c, 0.0, 1.0);
    if (clamped <= 0.0031308) return 12.92 * clamped;
    return 1.055 * std.math.pow(f32, clamped, 1.0 / 2.4) - 0.055;
}

fn cv_oklabToRgba(L: f32, a: f32, b: f32, alpha: f32): RgbaColor {
    const l_ = L + 0.3963377774 * a + 0.2158037573 * b;
    const m_ = L - 0.1055613458 * a - 0.0638541728 * b;
    const s_ = L - 0.0894841775 * a - 1.2914855480 * b;
    const l = l_ * l_ * l_;
    const m = m_ * m_ * m_;
    const s = s_ * s_ * s_;
    const r_lin = 4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
    const g_lin = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
    const b_lin = -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s;
    return RgbaColor.rgba(
        cv_clampU8(cv_linearToSrgb(r_lin) * 255.0),
        cv_clampU8(cv_linearToSrgb(g_lin) * 255.0),
        cv_clampU8(cv_linearToSrgb(b_lin) * 255.0),
        cv_clampU8(cv_clampF32(alpha, 0.0, 1.0) * 255.0),
    );
}

struct CvMixStop {
    color: RgbaColor,
    pct: f32?,
}

fn cv_parseColorMixStop(raw: []const u8, current_color: RgbaColor, depth: u8): CvMixStop? {
    const t = cv_trim(raw);
    if (t.len == 0) return null;

    // Check if trailing token is a percentage (e.g. `red 30%` or `hsl(120 100% 50%) 30%`)
    let depth_p: i32 = 0;
    let last_ws: usize = t.len;
    let i: usize = 0;
    while (i < t.len) : (i += 1) {
        if (t[i] == '(') {
            depth_p += 1;
        } else if (t[i] == ')') {
            if (depth_p > 0) depth_p -= 1;
        } else if (depth_p == 0 && cv_isSpace(t[i])) {
            last_ws = i;
        }
    }

    if (last_ws < t.len) {
        const left = cv_trim(t[0..last_ws]);
        const right = cv_trim(t[last_ws + 1 ..]);
        if (right.len >= 2 && right[right.len - 1] == '%') {
            if (p := cv_parseF32(right[0..right.len - 1])) {
                if (c := cv_parseColorDepth(left, current_color, depth + 1)) {
                    return CvMixStop{ color: c, pct: p };
                }
            }
        }
        // Also support leading percentage: `30% red`
        if (left.len >= 2 && left[left.len - 1] == '%') {
            if (p := cv_parseF32(left[0..left.len - 1])) {
                if (c := cv_parseColorDepth(right, current_color, depth + 1)) {
                    return CvMixStop{ color: c, pct: p };
                }
            }
        }
    }

    if (c := cv_parseColorDepth(t, current_color, depth + 1)) {
        return CvMixStop{ color: c, pct: null };
    }
    return null;
}

fn cv_parseColorMix(inner: []const u8, current_color: RgbaColor, depth: u8): RgbaColor? {
    if (depth >= 8) return null;
    // Split top-level commas: `in srgb, c1 [p1], c2 [p2]`
    let parts: [3][]const u8 = ["", "", ""];
    let count: usize = 0;
    let start: usize = 0;
    let p_depth: i32 = 0;
    let i: usize = 0;
    while (i <= inner.len) : (i += 1) {
        let is_sep = (i == inner.len);
        if (!is_sep) {
            if (inner[i] == '(') {
                p_depth += 1;
            } else if (inner[i] == ')') {
                if (p_depth > 0) p_depth -= 1;
            } else if (inner[i] == ',' && p_depth == 0) {
                is_sep = true;
            }
        }
        if (is_sep) {
            if (count >= 3) return null;
            parts[count] = cv_trim(inner[start..i]);
            count += 1;
            start = i + 1;
        }
    }
    if (count != 3) return null;

    // Validate color space prefix (`in srgb` / `in srgb-linear` / `in oklch` / `in oklab` / `in hsl`)
    if (!cv_startsWithIgnoreCase(parts[0], "in ") && !cv_startsWithIgnoreCase(parts[0], "in\t")) {
        return null;
    }

    const s1_opt = cv_parseColorMixStop(parts[1], current_color, depth);
    const s2_opt = cv_parseColorMixStop(parts[2], current_color, depth);
    if (s1_opt == null || s2_opt == null) return null;
    const s1 = s1_opt.?;
    const s2 = s2_opt.?;

    let p1: f32 = 50.0;
    let p2: f32 = 50.0;
    if (v1 := s1.pct) {
        if (v2 := s2.pct) {
            p1 = v1;
            p2 = v2;
        } else {
            p1 = v1;
            p2 = 100.0 - v1;
        }
    } else if (v2 := s2.pct) {
        p2 = v2;
        p1 = 100.0 - v2;
    }

    if (p1 < 0.0 || p2 < 0.0) return null;
    const sum = p1 + p2;
    if (sum <= 0.0) return null;

    let alpha_mult: f32 = 1.0;
    let w1: f32 = p1 / sum;
    let w2: f32 = p2 / sum;
    if (sum < 100.0) {
        alpha_mult = sum / 100.0;
    }

    const a1 = @as(f32, @floatFromInt(s1.color.a)) / 255.0;
    const a2 = @as(f32, @floatFromInt(s2.color.a)) / 255.0;
    const r1 = @as(f32, @floatFromInt(s1.color.r)) / 255.0;
    const g1 = @as(f32, @floatFromInt(s1.color.g)) / 255.0;
    const b1 = @as(f32, @floatFromInt(s1.color.b)) / 255.0;
    const r2 = @as(f32, @floatFromInt(s2.color.r)) / 255.0;
    const g2 = @as(f32, @floatFromInt(s2.color.g)) / 255.0;
    const b2 = @as(f32, @floatFromInt(s2.color.b)) / 255.0;

    const pm_a = a1 * w1 + a2 * w2;
    const out_a = pm_a * alpha_mult;
    if (pm_a <= 1.0e-6) {
        return RgbaColor.rgba(0, 0, 0, 0);
    }
    const out_r = (r1 * a1 * w1 + r2 * a2 * w2) / pm_a;
    const out_g = (g1 * a1 * w1 + g2 * a2 * w2) / pm_a;
    const out_b = (b1 * a1 * w1 + b2 * a2 * w2) / pm_a;
    return RgbaColor.rgba(
        cv_clampU8(out_r * 255.0),
        cv_clampU8(out_g * 255.0),
        cv_clampU8(out_b * 255.0),
        cv_clampU8(out_a * 255.0),
    );
}

fn cv_parseColorDepth(raw: []const u8, current_color: RgbaColor, depth: u8): RgbaColor? {
    if (depth >= 8) return null;
    const t = cv_trim(raw);
    if (t.len == 0) return null;
    if (cv_eqlIgnoreCase(t, "currentcolor")) return current_color;
    if (cv_eqlIgnoreCase(t, "transparent")) return RgbaColor.transparent();
    if (cv_eqlIgnoreCase(t, "black")) return RgbaColor.rgba(0, 0, 0, 255);
    if (cv_eqlIgnoreCase(t, "white")) return RgbaColor.rgba(255, 255, 255, 255);
    if (cv_eqlIgnoreCase(t, "red")) return RgbaColor.rgba(255, 0, 0, 255);
    if (cv_eqlIgnoreCase(t, "green")) return RgbaColor.rgba(0, 128, 0, 255);
    if (cv_eqlIgnoreCase(t, "lime")) return RgbaColor.rgba(0, 255, 0, 255);
    if (cv_eqlIgnoreCase(t, "blue")) return RgbaColor.rgba(0, 0, 255, 255);
    if (cv_eqlIgnoreCase(t, "yellow")) return RgbaColor.rgba(255, 255, 0, 255);
    if (cv_eqlIgnoreCase(t, "cyan") || cv_eqlIgnoreCase(t, "aqua")) return RgbaColor.rgba(0, 255, 255, 255);
    if (cv_eqlIgnoreCase(t, "magenta") || cv_eqlIgnoreCase(t, "fuchsia")) return RgbaColor.rgba(255, 0, 255, 255);
    if (cv_eqlIgnoreCase(t, "gray") || cv_eqlIgnoreCase(t, "grey")) return RgbaColor.rgba(128, 128, 128, 255);
    if (cv_eqlIgnoreCase(t, "orange")) return RgbaColor.rgba(255, 165, 0, 255);
    if (cv_eqlIgnoreCase(t, "purple")) return RgbaColor.rgba(128, 0, 128, 255);
    if (cv_eqlIgnoreCase(t, "navy")) return RgbaColor.rgba(0, 0, 128, 255);
    if (cv_eqlIgnoreCase(t, "silver")) return RgbaColor.rgba(192, 192, 192, 255);
    if (cv_eqlIgnoreCase(t, "maroon")) return RgbaColor.rgba(128, 0, 0, 255);
    if (cv_eqlIgnoreCase(t, "olive")) return RgbaColor.rgba(128, 128, 0, 255);
    if (cv_eqlIgnoreCase(t, "teal")) return RgbaColor.rgba(0, 128, 128, 255);
    if (cv_eqlIgnoreCase(t, "rebeccapurple")) return RgbaColor.rgba(102, 51, 153, 255);
    if (cv_eqlIgnoreCase(t, "pink")) return RgbaColor.rgba(255, 192, 203, 255);
    if (cv_eqlIgnoreCase(t, "gold")) return RgbaColor.rgba(255, 215, 0, 255);
    if (cv_eqlIgnoreCase(t, "coral")) return RgbaColor.rgba(255, 127, 80, 255);
    if (cv_eqlIgnoreCase(t, "crimson")) return RgbaColor.rgba(220, 20, 60, 255);
    if (cv_eqlIgnoreCase(t, "indigo")) return RgbaColor.rgba(75, 0, 130, 255);
    if (cv_eqlIgnoreCase(t, "violet")) return RgbaColor.rgba(238, 130, 238, 255);
    if (cv_eqlIgnoreCase(t, "brown")) return RgbaColor.rgba(165, 42, 42, 255);
    if (cv_eqlIgnoreCase(t, "salmon")) return RgbaColor.rgba(250, 128, 114, 255);
    if (cv_eqlIgnoreCase(t, "plum")) return RgbaColor.rgba(221, 160, 221, 255);
    if (cv_eqlIgnoreCase(t, "turquoise")) return RgbaColor.rgba(64, 224, 208, 255);

    if (t[0] == '#') {
        const hex = t[1..];
        if (hex.len == 3 || hex.len == 4) {
            const r = cv_hexByte(hex[0], hex[0]);
            const g = cv_hexByte(hex[1], hex[1]);
            const b = cv_hexByte(hex[2], hex[2]);
            if (r == null || g == null || b == null) return null;
            let a: u8 = 255;
            if (hex.len == 4) {
                const ao = cv_hexByte(hex[3], hex[3]);
                if (ao == null) return null;
                a = ao.?;
            }
            return RgbaColor.rgba(r.?, g.?, b.?, a);
        }
        if (hex.len == 6 || hex.len == 8) {
            const r = cv_hexByte(hex[0], hex[1]);
            const g = cv_hexByte(hex[2], hex[3]);
            const b = cv_hexByte(hex[4], hex[5]);
            if (r == null || g == null || b == null) return null;
            let a: u8 = 255;
            if (hex.len == 8) {
                const ao = cv_hexByte(hex[6], hex[7]);
                if (ao == null) return null;
                a = ao.?;
            }
            return RgbaColor.rgba(r.?, g.?, b.?, a);
        }
        return null;
    }

    if (t[t.len - 1] != ')') return null;

    // color-mix(...)
    if (t.len > 11 && cv_startsWithIgnoreCase(t, "color-mix(")) {
        return cv_parseColorMix(t[10..t.len - 1], current_color, depth);
    }

    // rgb(...) / rgba(...)
    if ((t.len > 5 && cv_startsWithIgnoreCase(t, "rgb(")) ||
        (t.len > 6 && cv_startsWithIgnoreCase(t, "rgba(")))
    {
        const prefix_len: usize = if (cv_startsWithIgnoreCase(t, "rgba(")) 5 else 4;
        let toks: [4][]const u8 = ["", "", "", ""];
        const count = cv_splitColorArgs(t[prefix_len..t.len - 1], &toks);
        if (count < 3) return null;
        const r_opt = cv_parsePercentOrNumber(toks[0], 255.0);
        const g_opt = cv_parsePercentOrNumber(toks[1], 255.0);
        const b_opt = cv_parsePercentOrNumber(toks[2], 255.0);
        if (r_opt == null || g_opt == null || b_opt == null) return null;
        let a_u8: u8 = 255;
        if (count >= 4) {
            if (av := cv_parseAlpha(toks[3])) {
                a_u8 = cv_clampU8(av * 255.0);
            } else {
                return null;
            }
        }
        return RgbaColor.rgba(cv_clampU8(r_opt.?), cv_clampU8(g_opt.?), cv_clampU8(b_opt.?), a_u8);
    }

    // hsl(...) / hsla(...)
    if ((t.len > 5 && cv_startsWithIgnoreCase(t, "hsl(")) ||
        (t.len > 6 && cv_startsWithIgnoreCase(t, "hsla(")))
    {
        const prefix_len: usize = if (cv_startsWithIgnoreCase(t, "hsla(")) 5 else 4;
        let toks: [4][]const u8 = ["", "", "", ""];
        const count = cv_splitColorArgs(t[prefix_len..t.len - 1], &toks);
        if (count < 3) return null;
        const h_opt = cv_parseAngleDeg(toks[0]);
        const s_opt = cv_parsePercentOrNumber(toks[1], 1.0);
        const l_opt = cv_parsePercentOrNumber(toks[2], 1.0);
        if (h_opt == null || s_opt == null || l_opt == null) return null;
        let alpha: f32 = 1.0;
        if (count >= 4) {
            if (av := cv_parseAlpha(toks[3])) {
                alpha = av;
            } else {
                return null;
            }
        }
        return cv_hslToRgb(h_opt.?, s_opt.?, l_opt.?, alpha);
    }

    // hwb(H W% B% [/ A])
    if (t.len > 5 && cv_startsWithIgnoreCase(t, "hwb(")) {
        let toks: [4][]const u8 = ["", "", "", ""];
        const count = cv_splitColorArgs(t[4..t.len - 1], &toks);
        if (count < 3) return null;
        const h_opt = cv_parseAngleDeg(toks[0]);
        const w_opt = cv_parsePercentOrNumber(toks[1], 1.0);
        const b_opt = cv_parsePercentOrNumber(toks[2], 1.0);
        if (h_opt == null || w_opt == null || b_opt == null) return null;
        let alpha: f32 = 1.0;
        if (count >= 4) {
            if (av := cv_parseAlpha(toks[3])) {
                alpha = av;
            } else {
                return null;
            }
        }
        let w = cv_clampF32(w_opt.?, 0.0, 1.0);
        let b = cv_clampF32(b_opt.?, 0.0, 1.0);
        if (w + b >= 1.0) {
            const gray = w / (w + b);
            const g8 = cv_clampU8(gray * 255.0);
            return RgbaColor.rgba(g8, g8, g8, cv_clampU8(alpha * 255.0));
        }
        const pure = cv_hslToRgb(h_opt.?, 1.0, 0.5, alpha);
        const scale = 1.0 - w - b;
        const r = (@as(f32, @floatFromInt(pure.r)) / 255.0) * scale + w;
        const g = (@as(f32, @floatFromInt(pure.g)) / 255.0) * scale + w;
        const bv = (@as(f32, @floatFromInt(pure.b)) / 255.0) * scale + w;
        return RgbaColor.rgba(cv_clampU8(r * 255.0), cv_clampU8(g * 255.0), cv_clampU8(bv * 255.0), cv_clampU8(alpha * 255.0));
    }

    // oklab(L a b [/ A])
    if (t.len > 7 && cv_startsWithIgnoreCase(t, "oklab(")) {
        let toks: [4][]const u8 = ["", "", "", ""];
        const count = cv_splitColorArgs(t[6..t.len - 1], &toks);
        if (count < 3) return null;
        const l_opt = cv_parsePercentOrNumber(toks[0], 1.0);
        const a_opt = cv_parsePercentOrNumber(toks[1], 0.4);
        const b_opt = cv_parsePercentOrNumber(toks[2], 0.4);
        if (l_opt == null || a_opt == null || b_opt == null) return null;
        let alpha: f32 = 1.0;
        if (count >= 4) {
            if (av := cv_parseAlpha(toks[3])) {
                alpha = av;
            } else {
                return null;
            }
        }
        return cv_oklabToRgba(l_opt.?, a_opt.?, b_opt.?, alpha);
    }

    // oklch(L C H [/ A])
    if (t.len > 7 && cv_startsWithIgnoreCase(t, "oklch(")) {
        let toks: [4][]const u8 = ["", "", "", ""];
        const count = cv_splitColorArgs(t[6..t.len - 1], &toks);
        if (count < 3) return null;
        const l_opt = cv_parsePercentOrNumber(toks[0], 1.0);
        const c_opt = cv_parsePercentOrNumber(toks[1], 0.4);
        const h_opt = cv_parseAngleDeg(toks[2]);
        if (l_opt == null || c_opt == null || h_opt == null) return null;
        let alpha: f32 = 1.0;
        if (count >= 4) {
            if (av := cv_parseAlpha(toks[3])) {
                alpha = av;
            } else {
                return null;
            }
        }
        const h_rad = h_opt.? * (3.14159265 / 180.0);
        const a = c_opt.? * std.math.cos(h_rad);
        const b = c_opt.? * std.math.sin(h_rad);
        return cv_oklabToRgba(l_opt.?, a, b, alpha);
    }

    return null;
}

/// Parse a CSS color value into `RgbaColor`.
/// Supports named colors, `currentColor`, `transparent`, hex (#rgb/#rgba/#rrggbb/#rrggbbaa),
/// `rgb()`/`rgba()`, `hsl()`/`hsla()`, `hwb()`, `oklab()`, `oklch()`, and `color-mix(in srgb, ...)`.
pub fn parseCssColor(raw: []const u8, current_color: RgbaColor): RgbaColor? {
    return cv_parseColorDepth(raw, current_color, 0);
}

fn cv_parseColor(raw: []const u8, current_color: RgbaColor): RgbaColor? {
    return parseCssColor(raw, current_color);
}

// ============================================================================
// List Marker Formatting (Migrated from WPT-verified cascade.cp)
// ============================================================================

fn cv_appendRomanStr(out_buf: []u8, pos_in: usize, n_in: i32, upper: bool): usize {
    let pos = pos_in;
    const vals: [13]i32 = [1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1];
    const upper_syms: [13][]const u8 = ["M", "CM", "D", "CD", "C", "XC", "L", "XL", "X", "IX", "V", "IV", "I"];
    const lower_syms: [13][]const u8 = ["m", "cm", "d", "cd", "c", "xc", "l", "xl", "x", "ix", "v", "iv", "i"];
    let rem = n_in;
    let ri: usize = 0;
    while (ri < 13) : (ri += 1) {
        while (rem >= vals[ri]) {
            const sym = if (upper) upper_syms[ri] else lower_syms[ri];
            if (pos + sym.len <= out_buf.len) {
                @memcpy(out_buf[pos .. pos + sym.len], sym);
                pos += sym.len;
            }
            rem -= vals[ri];
        }
    }
    return pos;
}

fn cv_appendAlphabeticStr(out_buf: []u8, pos_in: usize, n_in: i32, upper: bool): usize {
    let pos = pos_in;
    let tmp: [16]u8 = [0; 16];
    let tlen: usize = 0;
    let n = n_in;
    while (n > 0 && tlen < 16) {
        n -= 1;
        const rem: u8 = @intCast(@mod(n, 26));
        const base_ch: u8 = if (upper) 'A' else 'a';
        tmp[tlen] = base_ch + rem;
        tlen += 1;
        n = @divTrunc(n, 26);
    }
    let ti = tlen;
    while (ti > 0) {
        ti -= 1;
        if (pos < out_buf.len) {
            out_buf[pos] = tmp[ti];
            pos += 1;
        }
    }
    return pos;
}

fn cv_appendDecimalStr(out_buf: []u8, pos_in: usize, n_in: i32): usize {
    let pos = pos_in;
    let n: i64 = @as(i64, n_in);
    if (n < 0) {
        if (pos < out_buf.len) {
            out_buf[pos] = '-';
            pos += 1;
        }
        n = -n;
    }
    if (n == 0) {
        if (pos < out_buf.len) {
            out_buf[pos] = '0';
            pos += 1;
        }
        return pos;
    }
    let tmp: [20]u8 = [0; 20];
    let tlen: usize = 0;
    while (n > 0 && tlen < 20) {
        const d: u8 = @intCast(@mod(n, 10));
        tmp[tlen] = '0' + d;
        tlen += 1;
        n = @divTrunc(n, 10);
    }
    let ti = tlen;
    while (ti > 0) {
        ti -= 1;
        if (pos < out_buf.len) {
            out_buf[pos] = tmp[ti];
            pos += 1;
        }
    }
    return pos;
}

/// Format a list item marker string into `out_buf` for `kind` and 1-based `index`.
pub fn formatListMarker(kind: ListStyleTypeKind, index: i32, out_buf: []u8): []const u8 {
    if (kind == .None) return "";
    if (kind == .Disc) return "\xE2\x80\xA2";
    if (kind == .Circle) return "\xE2\x97\xA6";
    if (kind == .Square) return "\xE2\x96\xAA";

    let rlen: usize = 0;
    if ((kind == .UpperRoman || kind == .LowerRoman) && index != 0 && index > -4000 && index < 4000) {
        if (index < 0 && rlen < out_buf.len) {
            out_buf[rlen] = '-';
            rlen += 1;
        }
        const abs_n = if (index < 0) -index else index;
        rlen = cv_appendRomanStr(out_buf, rlen, abs_n, kind == .UpperRoman);
        if (rlen < out_buf.len) {
            out_buf[rlen] = '.';
            rlen += 1;
        }
        return out_buf[0..rlen];
    }
    if ((kind == .LowerAlpha || kind == .UpperAlpha) && index > 0) {
        rlen = cv_appendAlphabeticStr(out_buf, 0, index, kind == .UpperAlpha);
        if (rlen < out_buf.len) {
            out_buf[rlen] = '.';
            rlen += 1;
        }
        return out_buf[0..rlen];
    }
    if (kind == .DecimalLeadingZero && index > -10 && index < 10) {
        if (index < 0 && rlen < out_buf.len) {
            out_buf[rlen] = '-';
            rlen += 1;
        }
        if (rlen < out_buf.len) {
            out_buf[rlen] = '0';
            rlen += 1;
        }
        const abs_n = if (index < 0) -index else index;
        rlen = cv_appendDecimalStr(out_buf, rlen, abs_n);
        if (rlen < out_buf.len) {
            out_buf[rlen] = '.';
            rlen += 1;
        }
        return out_buf[0..rlen];
    }
    rlen = cv_appendDecimalStr(out_buf, 0, index);
    if (rlen < out_buf.len) {
        out_buf[rlen] = '.';
        rlen += 1;
    }
    return out_buf[0..rlen];
}

fn cv_parseBorderWidth(raw: []const u8, ctx: *const StyleContext, font_size_px: f32): f32? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "thin")) return 1.0;
    if (cv_eqlIgnoreCase(t, "medium")) return 3.0;
    if (cv_eqlIgnoreCase(t, "thick")) return 5.0;
    return resolveLengthPx(t, ctx, font_size_px);
}

fn cv_parseBorderStyle(raw: []const u8): BorderStyleKind? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "none")) return .None;
    if (cv_eqlIgnoreCase(t, "solid")) return .Solid;
    if (cv_eqlIgnoreCase(t, "dashed")) return .Dashed;
    if (cv_eqlIgnoreCase(t, "dotted")) return .Dotted;
    if (cv_eqlIgnoreCase(t, "double")) return .Double;
    if (cv_eqlIgnoreCase(t, "hidden")) return .Hidden;
    return null;
}

fn cv_parseOverflow(raw: []const u8): OverflowKind? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "visible")) return .Visible;
    if (cv_eqlIgnoreCase(t, "hidden")) return .Hidden;
    if (cv_eqlIgnoreCase(t, "scroll")) return .Scroll;
    if (cv_eqlIgnoreCase(t, "auto")) return .Auto;
    if (cv_eqlIgnoreCase(t, "clip")) return .Clip;
    return null;
}

fn cv_parseAlign(raw: []const u8): AlignKind? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "auto")) return .Auto;
    if (cv_eqlIgnoreCase(t, "stretch")) return .Stretch;
    if (cv_eqlIgnoreCase(t, "flex-start") || cv_eqlIgnoreCase(t, "start")) return .FlexStart;
    if (cv_eqlIgnoreCase(t, "flex-end") || cv_eqlIgnoreCase(t, "end")) return .FlexEnd;
    if (cv_eqlIgnoreCase(t, "center")) return .Center;
    if (cv_eqlIgnoreCase(t, "baseline")) return .Baseline;
    if (cv_eqlIgnoreCase(t, "space-between")) return .SpaceBetween;
    if (cv_eqlIgnoreCase(t, "space-around")) return .SpaceAround;
    if (cv_eqlIgnoreCase(t, "space-evenly")) return .SpaceEvenly;
    return null;
}

fn cv_parseTextTransform(raw: []const u8): TextTransformKind? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "none")) return .None;
    if (cv_eqlIgnoreCase(t, "capitalize")) return .Capitalize;
    if (cv_eqlIgnoreCase(t, "uppercase")) return .Uppercase;
    if (cv_eqlIgnoreCase(t, "lowercase")) return .Lowercase;
    return null;
}

fn cv_parseUnicodeBidi(raw: []const u8): UnicodeBidiKind? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "normal")) return .Normal;
    if (cv_eqlIgnoreCase(t, "embed")) return .Embed;
    if (cv_eqlIgnoreCase(t, "isolate")) return .Isolate;
    if (cv_eqlIgnoreCase(t, "bidi-override")) return .BidiOverride;
    if (cv_eqlIgnoreCase(t, "isolate-override")) return .IsolateOverride;
    if (cv_eqlIgnoreCase(t, "plaintext")) return .Plaintext;
    return null;
}

fn cv_parseTextDecorationStyle(raw: []const u8): TextDecorationStyleKind? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "solid")) return .Solid;
    if (cv_eqlIgnoreCase(t, "double")) return .Double;
    if (cv_eqlIgnoreCase(t, "dotted")) return .Dotted;
    if (cv_eqlIgnoreCase(t, "dashed")) return .Dashed;
    if (cv_eqlIgnoreCase(t, "wavy")) return .Wavy;
    return null;
}

fn cv_parseWordBreak(raw: []const u8): WordBreakKind? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "normal")) return .Normal;
    if (cv_eqlIgnoreCase(t, "break-all")) return .BreakAll;
    if (cv_eqlIgnoreCase(t, "keep-all")) return .KeepAll;
    if (cv_eqlIgnoreCase(t, "break-word")) return .BreakWord;
    return null;
}

fn cv_parseOverflowWrap(raw: []const u8): OverflowWrapKind? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "normal")) return .Normal;
    if (cv_eqlIgnoreCase(t, "break-word")) return .BreakWord;
    if (cv_eqlIgnoreCase(t, "anywhere")) return .Anywhere;
    return null;
}

fn cv_parseMixBlendMode(raw: []const u8): MixBlendModeKind? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "normal")) return .Normal;
    if (cv_eqlIgnoreCase(t, "multiply")) return .Multiply;
    if (cv_eqlIgnoreCase(t, "screen")) return .Screen;
    if (cv_eqlIgnoreCase(t, "overlay")) return .Overlay;
    if (cv_eqlIgnoreCase(t, "darken")) return .Darken;
    if (cv_eqlIgnoreCase(t, "lighten")) return .Lighten;
    if (cv_eqlIgnoreCase(t, "color-dodge")) return .ColorDodge;
    if (cv_eqlIgnoreCase(t, "color-burn")) return .ColorBurn;
    if (cv_eqlIgnoreCase(t, "hard-light")) return .HardLight;
    if (cv_eqlIgnoreCase(t, "soft-light")) return .SoftLight;
    if (cv_eqlIgnoreCase(t, "difference")) return .Difference;
    if (cv_eqlIgnoreCase(t, "exclusion")) return .Exclusion;
    if (cv_eqlIgnoreCase(t, "hue")) return .Hue;
    if (cv_eqlIgnoreCase(t, "saturation")) return .Saturation;
    if (cv_eqlIgnoreCase(t, "color")) return .Color;
    if (cv_eqlIgnoreCase(t, "luminosity")) return .Luminosity;
    return null;
}

fn cv_parseCursor(raw: []const u8): CursorKind? {
    const t = cv_trim(raw);
    if (cv_eqlIgnoreCase(t, "auto")) return .Auto;
    if (cv_eqlIgnoreCase(t, "default")) return .Default;
    if (cv_eqlIgnoreCase(t, "none")) return .None;
    if (cv_eqlIgnoreCase(t, "pointer")) return .Pointer;
    if (cv_eqlIgnoreCase(t, "text") || cv_eqlIgnoreCase(t, "vertical-text")) return .Text;
    if (cv_eqlIgnoreCase(t, "move") || cv_eqlIgnoreCase(t, "all-scroll")) return .Move;
    if (cv_eqlIgnoreCase(t, "wait")) return .Wait;
    if (cv_eqlIgnoreCase(t, "progress")) return .Progress;
    if (cv_eqlIgnoreCase(t, "crosshair") || cv_eqlIgnoreCase(t, "cell")) return .Crosshair;
    if (cv_eqlIgnoreCase(t, "not-allowed") || cv_eqlIgnoreCase(t, "no-drop")) return .NotAllowed;
    if (cv_eqlIgnoreCase(t, "grab")) return .Grab;
    if (cv_eqlIgnoreCase(t, "grabbing")) return .Grabbing;
    if (cv_eqlIgnoreCase(t, "help")) return .Help;
    if (cv_eqlIgnoreCase(t, "zoom-in")) return .ZoomIn;
    if (cv_eqlIgnoreCase(t, "zoom-out")) return .ZoomOut;
    if (cv_eqlIgnoreCase(t, "col-resize") ||
        cv_eqlIgnoreCase(t, "row-resize") ||
        cv_eqlIgnoreCase(t, "n-resize") ||
        cv_eqlIgnoreCase(t, "s-resize") ||
        cv_eqlIgnoreCase(t, "e-resize") ||
        cv_eqlIgnoreCase(t, "w-resize") ||
        cv_eqlIgnoreCase(t, "ne-resize") ||
        cv_eqlIgnoreCase(t, "nw-resize") ||
        cv_eqlIgnoreCase(t, "se-resize") ||
        cv_eqlIgnoreCase(t, "sw-resize") ||
        cv_eqlIgnoreCase(t, "ew-resize") ||
        cv_eqlIgnoreCase(t, "ns-resize") ||
        cv_eqlIgnoreCase(t, "nesw-resize") ||
        cv_eqlIgnoreCase(t, "nwse-resize"))
    {
        return .Resize;
    }
    return null;
}

fn cv_parseAspectRatio(raw: []const u8): f32? {
    let t = cv_trim(raw);
    if (t.len == 0 || cv_eqlIgnoreCase(t, "auto")) return null;
    if (cv_startsWithIgnoreCase(t, "auto ")) {
        t = cv_trim(t[5..]);
    }
    // Check for `W / H`
    let slash_pos: usize = t.len;
    let i: usize = 0;
    while (i < t.len) : (i += 1) {
        if (t[i] == '/') {
            slash_pos = i;
            break;
        }
    }
    if (slash_pos < t.len) {
        const w_opt = cv_parseF32(t[0..slash_pos]);
        const h_opt = cv_parseF32(t[slash_pos + 1 ..]);
        if (w := w_opt) {
            if (h := h_opt) {
                if (w > 0.0 && h > 0.0) return w / h;
            }
        }
        return null;
    }
    if (v := cv_parseF32(t)) {
        if (v > 0.0) return v;
    }
    return null;
}

fn cv_mulMatrix2D(a: [6]f32, b: [6]f32): [6]f32 {
    let out: [6]f32 = [
        a[0] * b[0] + a[2] * b[1],
        a[1] * b[0] + a[3] * b[1],
        a[0] * b[2] + a[2] * b[3],
        a[1] * b[2] + a[3] * b[3],
        a[0] * b[4] + a[2] * b[5] + a[4],
        a[1] * b[4] + a[3] * b[5] + a[5],
    ];
    return out;
}

struct CvTransformParsed {
    matrix: [6]f32,
    valid: bool,
}

fn cv_parseTransform2D(raw: []const u8, ctx: *const StyleContext, font_size_px: f32): CvTransformParsed {
    const t = cv_trim(raw);
    let mat: [6]f32 = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0];
    if (t.len == 0 || cv_eqlIgnoreCase(t, "none")) {
        return CvTransformParsed{ matrix: mat, valid: false };
    }
    let any_fn = false;
    let i: usize = 0;
    while (i < t.len) {
        while (i < t.len && cv_isSpace(t[i])) : (i += 1) {}
        if (i >= t.len) break;
        const fn_start = i;
        while (i < t.len && t[i] != '(' && !cv_isSpace(t[i])) : (i += 1) {}
        if (i >= t.len || t[i] != '(') break;
        const fn_name = t[fn_start..i];
        const close = cv_findMatchingParen(t, i);
        if (close >= t.len) break;
        const inner = cv_trim(t[i + 1 .. close]);
        i = close + 1;

        // Split comma-separated args (up to 6)
        let args: [6][]const u8 = ["", "", "", "", "", ""];
        let argc: usize = 0;
        let a_start: usize = 0;
        let p_depth: i32 = 0;
        let k: usize = 0;
        while (k <= inner.len) : (k += 1) {
            let is_sep = (k == inner.len);
            if (!is_sep) {
                if (inner[k] == '(') {
                    p_depth += 1;
                } else if (inner[k] == ')') {
                    if (p_depth > 0) p_depth -= 1;
                } else if (inner[k] == ',' && p_depth == 0) {
                    is_sep = true;
                }
            }
            if (is_sep) {
                const seg = cv_trim(inner[a_start..k]);
                if (seg.len > 0 && argc < 6) {
                    args[argc] = seg;
                    argc += 1;
                }
                a_start = k + 1;
            }
        }

        if (cv_eqlIgnoreCase(fn_name, "translate") || cv_eqlIgnoreCase(fn_name, "translate3d")) {
            const tx = if (argc >= 1) (resolveLengthPx(args[0], ctx, font_size_px) ?? 0.0) else @as(f32, 0.0);
            const ty = if (argc >= 2) (resolveLengthPx(args[1], ctx, font_size_px) ?? 0.0) else @as(f32, 0.0);
            const m2: [6]f32 = [1.0, 0.0, 0.0, 1.0, tx, ty];
            mat = cv_mulMatrix2D(mat, m2);
            any_fn = true;
        } else if (cv_eqlIgnoreCase(fn_name, "translatex")) {
            const tx = if (argc >= 1) (resolveLengthPx(args[0], ctx, font_size_px) ?? 0.0) else @as(f32, 0.0);
            const m2: [6]f32 = [1.0, 0.0, 0.0, 1.0, tx, 0.0];
            mat = cv_mulMatrix2D(mat, m2);
            any_fn = true;
        } else if (cv_eqlIgnoreCase(fn_name, "translatey")) {
            const ty = if (argc >= 1) (resolveLengthPx(args[0], ctx, font_size_px) ?? 0.0) else @as(f32, 0.0);
            const m2: [6]f32 = [1.0, 0.0, 0.0, 1.0, 0.0, ty];
            mat = cv_mulMatrix2D(mat, m2);
            any_fn = true;
        } else if (cv_eqlIgnoreCase(fn_name, "scale")) {
            const sx = if (argc >= 1) (cv_parseF32(args[0]) ?? 1.0) else @as(f32, 1.0);
            const sy = if (argc >= 2) (cv_parseF32(args[1]) ?? sx) else sx;
            const m2: [6]f32 = [sx, 0.0, 0.0, sy, 0.0, 0.0];
            mat = cv_mulMatrix2D(mat, m2);
            any_fn = true;
        } else if (cv_eqlIgnoreCase(fn_name, "scalex")) {
            const sx = if (argc >= 1) (cv_parseF32(args[0]) ?? 1.0) else @as(f32, 1.0);
            const m2: [6]f32 = [sx, 0.0, 0.0, 1.0, 0.0, 0.0];
            mat = cv_mulMatrix2D(mat, m2);
            any_fn = true;
        } else if (cv_eqlIgnoreCase(fn_name, "scaley")) {
            const sy = if (argc >= 1) (cv_parseF32(args[0]) ?? 1.0) else @as(f32, 1.0);
            const m2: [6]f32 = [1.0, 0.0, 0.0, sy, 0.0, 0.0];
            mat = cv_mulMatrix2D(mat, m2);
            any_fn = true;
        } else if (cv_eqlIgnoreCase(fn_name, "rotate") || cv_eqlIgnoreCase(fn_name, "rotatez")) {
            if (argc >= 1) {
                if (deg := cv_parseAngleDeg(args[0])) {
                    const rad = deg * (3.14159265 / 180.0);
                    const c = std.math.cos(rad);
                    const s = std.math.sin(rad);
                    const m2: [6]f32 = [c, s, -s, c, 0.0, 0.0];
                    mat = cv_mulMatrix2D(mat, m2);
                    any_fn = true;
                }
            }
        } else if (cv_eqlIgnoreCase(fn_name, "skewx")) {
            if (argc >= 1) {
                if (deg := cv_parseAngleDeg(args[0])) {
                    const rad = deg * (3.14159265 / 180.0);
                    const m2: [6]f32 = [1.0, 0.0, std.math.tan(rad), 1.0, 0.0, 0.0];
                    mat = cv_mulMatrix2D(mat, m2);
                    any_fn = true;
                }
            }
        } else if (cv_eqlIgnoreCase(fn_name, "skewy")) {
            if (argc >= 1) {
                if (deg := cv_parseAngleDeg(args[0])) {
                    const rad = deg * (3.14159265 / 180.0);
                    const m2: [6]f32 = [1.0, std.math.tan(rad), 0.0, 1.0, 0.0, 0.0];
                    mat = cv_mulMatrix2D(mat, m2);
                    any_fn = true;
                }
            }
        } else if (cv_eqlIgnoreCase(fn_name, "matrix") && argc == 6) {
            const a0 = cv_parseF32(args[0]) ?? 1.0;
            const a1 = cv_parseF32(args[1]) ?? 0.0;
            const a2 = cv_parseF32(args[2]) ?? 0.0;
            const a3 = cv_parseF32(args[3]) ?? 1.0;
            const a4 = cv_parseF32(args[4]) ?? 0.0;
            const a5 = cv_parseF32(args[5]) ?? 0.0;
            const m2: [6]f32 = [a0, a1, a2, a3, a4, a5];
            mat = cv_mulMatrix2D(mat, m2);
            any_fn = true;
        } else {
            // Recognize 3D / perspective transforms as establishing a transform containing block
            any_fn = true;
        }
    }
    return CvTransformParsed{ matrix: mat, valid: any_fn };
}

struct CvBoxShadowSummary {
    count: u8 = 0,
    max_blur: f32 = 0.0,
}

fn cv_parseBoxShadow(raw: []const u8, ctx: *const StyleContext, font_size_px: f32): CvBoxShadowSummary {
    const t = cv_trim(raw);
    if (t.len == 0 || cv_eqlIgnoreCase(t, "none")) {
        return CvBoxShadowSummary{ count: 0, max_blur: 0.0 };
    }
    let count: u8 = 0;
    let max_blur: f32 = 0.0;
    let start: usize = 0;
    let p_depth: i32 = 0;
    let i: usize = 0;
    while (i <= t.len) : (i += 1) {
        let is_sep = (i == t.len);
        if (!is_sep) {
            if (t[i] == '(') {
                p_depth += 1;
            } else if (t[i] == ')') {
                if (p_depth > 0) p_depth -= 1;
            } else if (t[i] == ',' && p_depth == 0) {
                is_sep = true;
            }
        }
        if (is_sep) {
            const seg = cv_trim(t[start..i]);
            if (seg.len > 0) {
                if (count < 255) count += 1;
                // Extract length tokens in this shadow; 3rd length is blur radius
                let len_idx: usize = 0;
                let k: usize = 0;
                let sp_depth: i32 = 0;
                while (k < seg.len) {
                    while (k < seg.len && cv_isSpace(seg[k])) : (k += 1) {}
                    const tok_s = k;
                    while (k < seg.len) : (k += 1) {
                        if (seg[k] == '(') {
                            sp_depth += 1;
                        } else if (seg[k] == ')') {
                            if (sp_depth > 0) sp_depth -= 1;
                        } else if (sp_depth == 0 && cv_isSpace(seg[k])) {
                            break;
                        }
                    }
                    if (k > tok_s) {
                        const tok = seg[tok_s..k];
                        if (px := resolveLengthPx(tok, ctx, font_size_px)) {
                            if (len_idx == 2 && px > max_blur) {
                                max_blur = px;
                            }
                            len_idx += 1;
                        }
                    }
                }
            }
            start = i + 1;
        }
    }
    return CvBoxShadowSummary{ count: count, max_blur: max_blur };
}

fn cv_isInheritedProperty(prop: []const u8): bool {
    if (cv_eqlIgnoreCase(prop, "font-size")) return true;
    if (cv_eqlIgnoreCase(prop, "font-weight")) return true;
    if (cv_eqlIgnoreCase(prop, "font-style")) return true;
    if (cv_eqlIgnoreCase(prop, "line-height")) return true;
    if (cv_eqlIgnoreCase(prop, "color")) return true;
    if (cv_eqlIgnoreCase(prop, "text-align")) return true;
    if (cv_eqlIgnoreCase(prop, "white-space")) return true;
    if (cv_eqlIgnoreCase(prop, "letter-spacing")) return true;
    if (cv_eqlIgnoreCase(prop, "word-spacing")) return true;
    if (cv_eqlIgnoreCase(prop, "text-indent")) return true;
    if (cv_eqlIgnoreCase(prop, "text-transform")) return true;
    if (cv_eqlIgnoreCase(prop, "word-break")) return true;
    if (cv_eqlIgnoreCase(prop, "overflow-wrap") || cv_eqlIgnoreCase(prop, "word-wrap")) return true;
    if (cv_eqlIgnoreCase(prop, "visibility")) return true;
    if (cv_eqlIgnoreCase(prop, "direction")) return true;
    if (cv_eqlIgnoreCase(prop, "writing-mode")) return true;
    if (cv_eqlIgnoreCase(prop, "border-collapse")) return true;
    if (cv_eqlIgnoreCase(prop, "border-spacing")) return true;
    if (cv_eqlIgnoreCase(prop, "caption-side")) return true;
    if (cv_eqlIgnoreCase(prop, "empty-cells")) return true;
    if (cv_eqlIgnoreCase(prop, "list-style-type")) return true;
    if (cv_eqlIgnoreCase(prop, "list-style-position")) return true;
    if (cv_eqlIgnoreCase(prop, "pointer-events")) return true;
    if (cv_eqlIgnoreCase(prop, "cursor")) return true;
    return false;
}

// ============================================================================
// ComputedValues: Aggregated Stylo Style Container
// ============================================================================

pub struct ComputedValues {
    // Inherited structs
    inherited_font: InheritedFont = InheritedFont{},
    inherited_text: InheritedText = InheritedText{},
    inherited_box: InheritedBox = InheritedBox{},
    inherited_table: InheritedTable = InheritedTable{},
    inherited_list: InheritedList = InheritedList{},

    // Reset structs
    box: BoxStyle = BoxStyle{},
    position: PositionStyle = PositionStyle{},
    flex_grid: FlexGridStyle = FlexGridStyle{},
    mpb: MarginPaddingBorder = MarginPaddingBorder{},
    effects: BackgroundEffects = BackgroundEffects{},

    // Extended Moli + WPT structs (all default-initialized for full backward compatibility)
    text_extra: TextExtra = TextExtra{},
    visual: VisualEffects = VisualEffects{},
    containment: ContainmentStyle = ContainmentStyle{},
    grid_extra: GridExtra = GridExtra{},
    generated: GeneratedContentStyle = GeneratedContentStyle{},

    static fn initial(): ComputedValues {
        return ComputedValues{}
    }

    /// Create child ComputedValues by copying all Inherited structs & inherited extended fields
    /// from `parent` while resetting all Reset structs to their CSS initial values.
    static fn inheritFrom(parent: *const ComputedValues): ComputedValues {
        let out = ComputedValues{}
        out.inherited_font = parent.inherited_font;
        out.inherited_text = parent.inherited_text;
        out.inherited_box = parent.inherited_box;
        out.inherited_table = parent.inherited_table;
        out.inherited_list = parent.inherited_list;
        // Inherited fields in extended structs
        out.text_extra.text_transform = parent.text_extra.text_transform;
        out.text_extra.word_break = parent.text_extra.word_break;
        out.text_extra.overflow_wrap = parent.text_extra.overflow_wrap;
        out.text_extra.letter_spacing_px = parent.inherited_text.letter_spacing_px;
        out.text_extra.word_spacing_px = parent.inherited_text.word_spacing_px;
        out.text_extra.text_indent_px = parent.inherited_text.text_indent_px;
        out.visual.pointer_events_none = parent.visual.pointer_events_none;
        out.visual.cursor_kind = parent.visual.cursor_kind;
        return out;
    }

    fn setMarginSide(*_, side: PhysicalSide, val: DimValue) {
        if (side == .Top) {
            _.mpb.margin_top = val;
        } else if (side == .Right) {
            _.mpb.margin_right = val;
        } else if (side == .Bottom) {
            _.mpb.margin_bottom = val;
        } else {
            _.mpb.margin_left = val;
        }
    }

    fn setPaddingSide(*_, side: PhysicalSide, px_val: f32) {
        const clamped: f32 = if (px_val < 0.0) 0.0 else px_val;
        if (side == .Top) {
            _.mpb.padding_top_px = clamped;
        } else if (side == .Right) {
            _.mpb.padding_right_px = clamped;
        } else if (side == .Bottom) {
            _.mpb.padding_bottom_px = clamped;
        } else {
            _.mpb.padding_left_px = clamped;
        }
    }

    fn setInsetSide(*_, side: PhysicalSide, val: DimValue) {
        if (side == .Top) {
            _.position.top = val;
        } else if (side == .Right) {
            _.position.right = val;
        } else if (side == .Bottom) {
            _.position.bottom = val;
        } else {
            _.position.left = val;
        }
    }

    fn setBorderWidthSide(*_, side: PhysicalSide, px_val: f32) {
        const clamped: f32 = if (px_val < 0.0) 0.0 else px_val;
        if (side == .Top) {
            _.mpb.border_top_width_px = clamped;
        } else if (side == .Right) {
            _.mpb.border_right_width_px = clamped;
        } else if (side == .Bottom) {
            _.mpb.border_bottom_width_px = clamped;
        } else {
            _.mpb.border_left_width_px = clamped;
        }
    }

    fn copySinglePropertyFrom(*_, prop: []const u8, src: *const ComputedValues) {
        if (cv_eqlIgnoreCase(prop, "font-size")) {
            _.inherited_font.font_size_px = src.inherited_font.font_size_px;
        } else if (cv_eqlIgnoreCase(prop, "font-weight")) {
            _.inherited_font.font_weight = src.inherited_font.font_weight;
        } else if (cv_eqlIgnoreCase(prop, "font-style")) {
            _.inherited_font.font_style = src.inherited_font.font_style;
        } else if (cv_eqlIgnoreCase(prop, "line-height")) {
            _.inherited_font.line_height_px = src.inherited_font.line_height_px;
            _.inherited_font.line_height_is_normal = src.inherited_font.line_height_is_normal;
        } else if (cv_eqlIgnoreCase(prop, "color")) {
            _.inherited_text.color = src.inherited_text.color;
        } else if (cv_eqlIgnoreCase(prop, "text-align")) {
            _.inherited_text.text_align = src.inherited_text.text_align;
        } else if (cv_eqlIgnoreCase(prop, "white-space")) {
            _.inherited_text.white_space = src.inherited_text.white_space;
        } else if (cv_eqlIgnoreCase(prop, "letter-spacing")) {
            _.inherited_text.letter_spacing_px = src.inherited_text.letter_spacing_px;
            _.text_extra.letter_spacing_px = src.text_extra.letter_spacing_px;
        } else if (cv_eqlIgnoreCase(prop, "word-spacing")) {
            _.inherited_text.word_spacing_px = src.inherited_text.word_spacing_px;
            _.text_extra.word_spacing_px = src.text_extra.word_spacing_px;
        } else if (cv_eqlIgnoreCase(prop, "text-indent")) {
            _.inherited_text.text_indent_px = src.inherited_text.text_indent_px;
            _.text_extra.text_indent_px = src.text_extra.text_indent_px;
        } else if (cv_eqlIgnoreCase(prop, "text-transform")) {
            _.text_extra.text_transform = src.text_extra.text_transform;
        } else if (cv_eqlIgnoreCase(prop, "unicode-bidi")) {
            _.text_extra.unicode_bidi = src.text_extra.unicode_bidi;
        } else if (cv_eqlIgnoreCase(prop, "vertical-align")) {
            _.text_extra.vertical_align = src.text_extra.vertical_align;
            _.text_extra.vertical_align_px = src.text_extra.vertical_align_px;
        } else if (cv_eqlIgnoreCase(prop, "text-decoration-line")) {
            _.text_extra.text_decoration_line = src.text_extra.text_decoration_line;
        } else if (cv_eqlIgnoreCase(prop, "text-decoration-style")) {
            _.text_extra.text_decoration_style = src.text_extra.text_decoration_style;
        } else if (cv_eqlIgnoreCase(prop, "text-decoration-color")) {
            _.text_extra.text_decoration_color = src.text_extra.text_decoration_color;
        } else if (cv_eqlIgnoreCase(prop, "text-decoration")) {
            _.text_extra.text_decoration_line = src.text_extra.text_decoration_line;
            _.text_extra.text_decoration_style = src.text_extra.text_decoration_style;
            _.text_extra.text_decoration_color = src.text_extra.text_decoration_color;
        } else if (cv_eqlIgnoreCase(prop, "word-break")) {
            _.text_extra.word_break = src.text_extra.word_break;
        } else if (cv_eqlIgnoreCase(prop, "overflow-wrap") || cv_eqlIgnoreCase(prop, "word-wrap")) {
            _.text_extra.overflow_wrap = src.text_extra.overflow_wrap;
        } else if (cv_eqlIgnoreCase(prop, "text-overflow")) {
            _.text_extra.text_overflow = src.text_extra.text_overflow;
        } else if (cv_eqlIgnoreCase(prop, "visibility")) {
            _.inherited_box.visibility = src.inherited_box.visibility;
        } else if (cv_eqlIgnoreCase(prop, "direction")) {
            _.inherited_box.direction = src.inherited_box.direction;
        } else if (cv_eqlIgnoreCase(prop, "writing-mode")) {
            _.inherited_box.writing_mode = src.inherited_box.writing_mode;
        } else if (cv_eqlIgnoreCase(prop, "border-collapse")) {
            _.inherited_table.border_collapse = src.inherited_table.border_collapse;
        } else if (cv_eqlIgnoreCase(prop, "caption-side")) {
            _.inherited_table.caption_side = src.inherited_table.caption_side;
        } else if (cv_eqlIgnoreCase(prop, "list-style-type")) {
            _.inherited_list.list_style_type = src.inherited_list.list_style_type;
        } else if (cv_eqlIgnoreCase(prop, "list-style-position")) {
            _.inherited_list.list_style_position = src.inherited_list.list_style_position;
        } else if (cv_eqlIgnoreCase(prop, "display")) {
            _.box.display = src.box.display;
        } else if (cv_eqlIgnoreCase(prop, "box-sizing")) {
            _.box.box_sizing = src.box.box_sizing;
        } else if (cv_eqlIgnoreCase(prop, "width")) {
            _.box.width = src.box.width;
        } else if (cv_eqlIgnoreCase(prop, "height")) {
            _.box.height = src.box.height;
        } else if (cv_eqlIgnoreCase(prop, "position")) {
            _.position.position = src.position.position;
        } else if (cv_eqlIgnoreCase(prop, "top")) {
            _.position.top = src.position.top;
        } else if (cv_eqlIgnoreCase(prop, "right")) {
            _.position.right = src.position.right;
        } else if (cv_eqlIgnoreCase(prop, "bottom")) {
            _.position.bottom = src.position.bottom;
        } else if (cv_eqlIgnoreCase(prop, "left")) {
            _.position.left = src.position.left;
        } else if (cv_eqlIgnoreCase(prop, "z-index")) {
            _.position.z_index = src.position.z_index;
            _.position.z_index_auto = src.position.z_index_auto;
        } else if (cv_eqlIgnoreCase(prop, "margin-top")) {
            _.mpb.margin_top = src.mpb.margin_top;
        } else if (cv_eqlIgnoreCase(prop, "margin-right")) {
            _.mpb.margin_right = src.mpb.margin_right;
        } else if (cv_eqlIgnoreCase(prop, "margin-bottom")) {
            _.mpb.margin_bottom = src.mpb.margin_bottom;
        } else if (cv_eqlIgnoreCase(prop, "margin-left")) {
            _.mpb.margin_left = src.mpb.margin_left;
        } else if (cv_eqlIgnoreCase(prop, "padding-top")) {
            _.mpb.padding_top_px = src.mpb.padding_top_px;
        } else if (cv_eqlIgnoreCase(prop, "padding-right")) {
            _.mpb.padding_right_px = src.mpb.padding_right_px;
        } else if (cv_eqlIgnoreCase(prop, "padding-bottom")) {
            _.mpb.padding_bottom_px = src.mpb.padding_bottom_px;
        } else if (cv_eqlIgnoreCase(prop, "padding-left")) {
            _.mpb.padding_left_px = src.mpb.padding_left_px;
        } else if (cv_eqlIgnoreCase(prop, "background-color")) {
            _.effects.background_color = src.effects.background_color;
        } else if (cv_eqlIgnoreCase(prop, "opacity")) {
            _.effects.opacity = src.effects.opacity;
        } else if (cv_eqlIgnoreCase(prop, "flex-direction")) {
            _.flex_grid.flex_direction = src.flex_grid.flex_direction;
        } else if (cv_eqlIgnoreCase(prop, "flex-wrap")) {
            _.flex_grid.flex_wrap = src.flex_grid.flex_wrap;
        } else if (cv_eqlIgnoreCase(prop, "justify-content")) {
            _.flex_grid.justify_content = src.flex_grid.justify_content;
        } else if (cv_eqlIgnoreCase(prop, "align-items")) {
            _.flex_grid.align_items = src.flex_grid.align_items;
        } else if (cv_eqlIgnoreCase(prop, "align-self")) {
            _.flex_grid.align_self = src.flex_grid.align_self;
        } else if (cv_eqlIgnoreCase(prop, "flex-grow")) {
            _.flex_grid.flex_grow = src.flex_grid.flex_grow;
        } else if (cv_eqlIgnoreCase(prop, "flex-shrink")) {
            _.flex_grid.flex_shrink = src.flex_grid.flex_shrink;
        } else if (cv_eqlIgnoreCase(prop, "order")) {
            _.flex_grid.order = src.flex_grid.order;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "mix-blend-mode")) {
            _.visual.mix_blend_mode = src.visual.mix_blend_mode;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "isolation")) {
            _.visual.isolation = src.visual.isolation;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "filter") || cv_eqlIgnoreCase(prop, "backdrop-filter")) {
            _.visual.has_filter_effect = src.visual.has_filter_effect;
            _.visual.establishes_filter_containing_block = src.visual.establishes_filter_containing_block;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "clip-path")) {
            _.visual.has_clip_path = src.visual.has_clip_path;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "mask") || cv_eqlIgnoreCase(prop, "-webkit-mask") || cv_eqlIgnoreCase(prop, "mask-image")) {
            _.visual.has_mask = src.visual.has_mask;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "transform")) {
            _.visual.transform_matrix = src.visual.transform_matrix;
            _.visual.has_transform = src.visual.has_transform;
            _.visual.establishes_transform_containing_block = src.visual.establishes_transform_containing_block;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "box-shadow")) {
            _.visual.box_shadow_count = src.visual.box_shadow_count;
            _.visual.box_shadow_blur = src.visual.box_shadow_blur;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "outline")) {
            _.visual.outline_width_px = src.visual.outline_width_px;
            _.visual.outline_style = src.visual.outline_style;
            _.visual.outline_color = src.visual.outline_color;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "outline-width")) {
            _.visual.outline_width_px = src.visual.outline_width_px;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "outline-style")) {
            _.visual.outline_style = src.visual.outline_style;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "outline-color")) {
            _.visual.outline_color = src.visual.outline_color;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "outline-offset")) {
            _.visual.outline_offset_px = src.visual.outline_offset_px;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "pointer-events")) {
            _.visual.pointer_events_none = src.visual.pointer_events_none;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "cursor")) {
            _.visual.cursor_kind = src.visual.cursor_kind;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "aspect-ratio")) {
            _.containment.aspect_ratio = src.containment.aspect_ratio;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "contain")) {
            _.containment.contain_layout = src.containment.contain_layout;
            _.containment.contain_paint = src.containment.contain_paint;
            _.containment.contain_size = src.containment.contain_size;
            _.containment.contain_style = src.containment.contain_style;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "will-change")) {
            _.containment.will_change_containment = src.containment.will_change_containment;
            _.containment.will_change_position = src.containment.will_change_position;
            _.containment.will_change_stacking_context = src.containment.will_change_stacking_context;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "scrollbar-width")) {
            _.containment.scrollbar_width = src.containment.scrollbar_width;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "scrollbar-gutter")) {
            _.containment.scrollbar_gutter_stable = src.containment.scrollbar_gutter_stable;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "grid-template-columns")) {
            _.grid_extra.grid_template_columns_raw = src.grid_extra.grid_template_columns_raw;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "grid-template-rows")) {
            _.grid_extra.grid_template_rows_raw = src.grid_extra.grid_template_rows_raw;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "grid-auto-flow")) {
            _.grid_extra.grid_auto_flow = src.grid_extra.grid_auto_flow;
            _.flex_grid.grid_auto_flow_column = src.flex_grid.grid_auto_flow_column;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "content")) {
            _.generated.content_kind = src.generated.content_kind;
            _.generated.content_buf = src.generated.content_buf;
            _.generated.content_len = src.generated.content_len;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "counter-reset")) {
            _.generated.counter_reset_raw = src.generated.counter_reset_raw;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "counter-increment")) {
            _.generated.counter_increment_raw = src.generated.counter_increment_raw;
            return;
        }
    }

    fn applyDeclaration(
        *_,
        prop_raw: []const u8,
        val_raw: []const u8,
        ctx: *const StyleContext,
        parent: (*const ComputedValues)?,
    ) {
        const prop = cv_trim(prop_raw);
        const val = cv_trim(val_raw);
        if (prop.len == 0 || val.len == 0) return;

        // 1. Handle CSS-wide keywords (initial, inherit, unset, revert, revert-layer)
        const kw = parseCssWideKeyword(val);
        if (kw != .None) {
            const init_vals = ComputedValues.initial();
            if (kw == .Initial) {
                _.copySinglePropertyFrom(prop, &init_vals);
                return;
            }
            if (kw == .Inherit) {
                if (p := parent) {
                    _.copySinglePropertyFrom(prop, p);
                } else {
                    _.copySinglePropertyFrom(prop, &init_vals);
                }
                return;
            }
            // Unset / Revert / RevertLayer: inherited properties inherit, non-inherited reset to initial
            if (cv_isInheritedProperty(prop)) {
                if (p := parent) {
                    _.copySinglePropertyFrom(prop, p);
                } else {
                    _.copySinglePropertyFrom(prop, &init_vals);
                }
            } else {
                _.copySinglePropertyFrom(prop, &init_vals);
            }
            return;
        }

        const em_px = _.inherited_font.font_size_px;
        const dir = _.inherited_box.direction;
        const wm = _.inherited_box.writing_mode;

        // 2. Inherited Font
        if (cv_eqlIgnoreCase(prop, "font-size")) {
            if (val[val.len - 1] == '%') {
                if (pct := cv_parseF32(val[0..val.len - 1])) {
                    _.inherited_font.font_size_px = ctx.parent_font_size * (pct / 100.0);
                }
            } else if (px_val := resolveLengthPx(val, ctx, ctx.parent_font_size)) {
                _.inherited_font.font_size_px = px_val;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "font-weight")) {
            if (cv_eqlIgnoreCase(val, "normal")) {
                _.inherited_font.font_weight = 400;
            } else if (cv_eqlIgnoreCase(val, "bold")) {
                _.inherited_font.font_weight = 700;
            } else if (w := cv_parseI32(val)) {
                if (w >= 1 && w <= 1000) _.inherited_font.font_weight = @intCast(w);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "font-style")) {
            if (cv_eqlIgnoreCase(val, "normal")) {
                _.inherited_font.font_style = .Normal;
            } else if (cv_eqlIgnoreCase(val, "italic")) {
                _.inherited_font.font_style = .Italic;
            } else if (cv_eqlIgnoreCase(val, "oblique")) {
                _.inherited_font.font_style = .Oblique;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "line-height")) {
            if (cv_eqlIgnoreCase(val, "normal")) {
                _.inherited_font.line_height_is_normal = true;
                _.inherited_font.line_height_px = em_px * 1.2;
            } else if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.inherited_font.line_height_is_normal = false;
                _.inherited_font.line_height_px = px_val;
            } else if (mult := cv_parseF32(val)) {
                _.inherited_font.line_height_is_normal = false;
                _.inherited_font.line_height_px = mult * em_px;
            }
            return;
        }

        // 3. Inherited Text
        if (cv_eqlIgnoreCase(prop, "color")) {
            if (cv_eqlIgnoreCase(val, "currentcolor")) {
                if (p := parent) {
                    _.inherited_text.color = p.inherited_text.color;
                }
            } else if (c := cv_parseColor(val, _.inherited_text.color)) {
                _.inherited_text.color = c;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "text-align")) {
            if (cv_eqlIgnoreCase(val, "start")) {
                _.inherited_text.text_align = .Start;
            } else if (cv_eqlIgnoreCase(val, "end")) {
                _.inherited_text.text_align = .End;
            } else if (cv_eqlIgnoreCase(val, "left")) {
                _.inherited_text.text_align = .Left;
            } else if (cv_eqlIgnoreCase(val, "right")) {
                _.inherited_text.text_align = .Right;
            } else if (cv_eqlIgnoreCase(val, "center")) {
                _.inherited_text.text_align = .Center;
            } else if (cv_eqlIgnoreCase(val, "justify")) {
                _.inherited_text.text_align = .Justify;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "white-space")) {
            if (cv_eqlIgnoreCase(val, "normal")) {
                _.inherited_text.white_space = .Normal;
            } else if (cv_eqlIgnoreCase(val, "nowrap")) {
                _.inherited_text.white_space = .NoWrap;
            } else if (cv_eqlIgnoreCase(val, "pre")) {
                _.inherited_text.white_space = .Pre;
            } else if (cv_eqlIgnoreCase(val, "pre-wrap")) {
                _.inherited_text.white_space = .PreWrap;
            } else if (cv_eqlIgnoreCase(val, "pre-line")) {
                _.inherited_text.white_space = .PreLine;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "letter-spacing")) {
            if (cv_eqlIgnoreCase(val, "normal")) {
                _.inherited_text.letter_spacing_px = 0.0;
                _.text_extra.letter_spacing_px = 0.0;
            } else if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.inherited_text.letter_spacing_px = px_val;
                _.text_extra.letter_spacing_px = px_val;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "word-spacing")) {
            if (cv_eqlIgnoreCase(val, "normal")) {
                _.inherited_text.word_spacing_px = 0.0;
                _.text_extra.word_spacing_px = 0.0;
            } else if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.inherited_text.word_spacing_px = px_val;
                _.text_extra.word_spacing_px = px_val;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "text-indent")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.inherited_text.text_indent_px = px_val;
                _.text_extra.text_indent_px = px_val;
            }
            return;
        }

        // 4. Inherited Box (visibility, direction, writing-mode)
        if (cv_eqlIgnoreCase(prop, "visibility")) {
            if (cv_eqlIgnoreCase(val, "visible")) {
                _.inherited_box.visibility = .Visible;
            } else if (cv_eqlIgnoreCase(val, "hidden")) {
                _.inherited_box.visibility = .Hidden;
            } else if (cv_eqlIgnoreCase(val, "collapse")) {
                _.inherited_box.visibility = .Collapse;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "direction")) {
            if (cv_eqlIgnoreCase(val, "rtl")) {
                _.inherited_box.direction = .Rtl;
            } else if (cv_eqlIgnoreCase(val, "ltr")) {
                _.inherited_box.direction = .Ltr;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "writing-mode")) {
            if (cv_eqlIgnoreCase(val, "horizontal-tb")) {
                _.inherited_box.writing_mode = .HorizontalTb;
            } else if (cv_eqlIgnoreCase(val, "vertical-rl")) {
                _.inherited_box.writing_mode = .VerticalRl;
            } else if (cv_eqlIgnoreCase(val, "vertical-lr")) {
                _.inherited_box.writing_mode = .VerticalLr;
            }
            return;
        }

        // 5. Inherited Table & List
        if (cv_eqlIgnoreCase(prop, "border-collapse")) {
            if (cv_eqlIgnoreCase(val, "collapse")) {
                _.inherited_table.border_collapse = .Collapse;
            } else if (cv_eqlIgnoreCase(val, "separate")) {
                _.inherited_table.border_collapse = .Separate;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-spacing")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.inherited_table.border_spacing_h_px = px_val;
                _.inherited_table.border_spacing_v_px = px_val;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "caption-side")) {
            if (cv_eqlIgnoreCase(val, "bottom")) {
                _.inherited_table.caption_side = .Bottom;
            } else if (cv_eqlIgnoreCase(val, "top")) {
                _.inherited_table.caption_side = .Top;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "list-style-type")) {
            if (cv_eqlIgnoreCase(val, "disc")) {
                _.inherited_list.list_style_type = .Disc;
            } else if (cv_eqlIgnoreCase(val, "circle")) {
                _.inherited_list.list_style_type = .Circle;
            } else if (cv_eqlIgnoreCase(val, "square")) {
                _.inherited_list.list_style_type = .Square;
            } else if (cv_eqlIgnoreCase(val, "decimal")) {
                _.inherited_list.list_style_type = .Decimal;
            } else if (cv_eqlIgnoreCase(val, "decimal-leading-zero")) {
                _.inherited_list.list_style_type = .DecimalLeadingZero;
            } else if (cv_eqlIgnoreCase(val, "lower-alpha") || cv_eqlIgnoreCase(val, "lower-latin")) {
                _.inherited_list.list_style_type = .LowerAlpha;
            } else if (cv_eqlIgnoreCase(val, "upper-alpha") || cv_eqlIgnoreCase(val, "upper-latin")) {
                _.inherited_list.list_style_type = .UpperAlpha;
            } else if (cv_eqlIgnoreCase(val, "lower-roman")) {
                _.inherited_list.list_style_type = .LowerRoman;
            } else if (cv_eqlIgnoreCase(val, "upper-roman")) {
                _.inherited_list.list_style_type = .UpperRoman;
            } else if (cv_eqlIgnoreCase(val, "none")) {
                _.inherited_list.list_style_type = .None;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "list-style-position")) {
            if (cv_eqlIgnoreCase(val, "inside")) {
                _.inherited_list.list_style_position = .Inside;
            } else if (cv_eqlIgnoreCase(val, "outside")) {
                _.inherited_list.list_style_position = .Outside;
            }
            return;
        }

        // 6. BoxStyle
        if (cv_eqlIgnoreCase(prop, "display")) {
            if (cv_eqlIgnoreCase(val, "inline")) {
                _.box.display = .Inline;
            } else if (cv_eqlIgnoreCase(val, "block")) {
                _.box.display = .Block;
            } else if (cv_eqlIgnoreCase(val, "inline-block")) {
                _.box.display = .InlineBlock;
            } else if (cv_eqlIgnoreCase(val, "flex")) {
                _.box.display = .Flex;
            } else if (cv_eqlIgnoreCase(val, "inline-flex")) {
                _.box.display = .InlineFlex;
            } else if (cv_eqlIgnoreCase(val, "grid")) {
                _.box.display = .Grid;
            } else if (cv_eqlIgnoreCase(val, "inline-grid")) {
                _.box.display = .InlineGrid;
            } else if (cv_eqlIgnoreCase(val, "table")) {
                _.box.display = .Table;
            } else if (cv_eqlIgnoreCase(val, "table-row")) {
                _.box.display = .TableRow;
            } else if (cv_eqlIgnoreCase(val, "table-cell")) {
                _.box.display = .TableCell;
            } else if (cv_eqlIgnoreCase(val, "list-item")) {
                _.box.display = .ListItem;
            } else if (cv_eqlIgnoreCase(val, "contents")) {
                _.box.display = .Contents;
            } else if (cv_eqlIgnoreCase(val, "none")) {
                _.box.display = .None;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "box-sizing")) {
            if (cv_eqlIgnoreCase(val, "border-box")) {
                _.box.box_sizing = .BorderBox;
            } else if (cv_eqlIgnoreCase(val, "content-box")) {
                _.box.box_sizing = .ContentBox;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "overflow")) {
            if (ov := cv_parseOverflow(val)) {
                _.box.overflow_x = ov;
                _.box.overflow_y = ov;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "overflow-x")) {
            if (ov := cv_parseOverflow(val)) _.box.overflow_x = ov;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "overflow-y")) {
            if (ov := cv_parseOverflow(val)) _.box.overflow_y = ov;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "float")) {
            if (cv_eqlIgnoreCase(val, "left")) {
                _.box.float_mode = .Left;
            } else if (cv_eqlIgnoreCase(val, "right")) {
                _.box.float_mode = .Right;
            } else if (cv_eqlIgnoreCase(val, "none")) {
                _.box.float_mode = .None;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "clear")) {
            if (cv_eqlIgnoreCase(val, "left")) {
                _.box.clear_mode = .Left;
            } else if (cv_eqlIgnoreCase(val, "right")) {
                _.box.clear_mode = .Right;
            } else if (cv_eqlIgnoreCase(val, "both")) {
                _.box.clear_mode = .Both;
            } else if (cv_eqlIgnoreCase(val, "none")) {
                _.box.clear_mode = .None;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "table-layout")) {
            if (cv_eqlIgnoreCase(val, "fixed")) {
                _.box.table_layout = .Fixed;
            } else if (cv_eqlIgnoreCase(val, "auto")) {
                _.box.table_layout = .Auto;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "width")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.box.width = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "height")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.box.height = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "min-width")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.box.min_width = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "min-height")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.box.min_height = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "max-width")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.box.max_width = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "max-height")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.box.max_height = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "inline-size")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                if (wm == .HorizontalTb) {
                    _.box.width = d;
                } else {
                    _.box.height = d;
                }
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "block-size")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                if (wm == .HorizontalTb) {
                    _.box.height = d;
                } else {
                    _.box.width = d;
                }
            }
            return;
        }

        // 7. PositionStyle & Logical Insets
        if (cv_eqlIgnoreCase(prop, "position")) {
            if (cv_eqlIgnoreCase(val, "static")) {
                _.position.position = .Static;
            } else if (cv_eqlIgnoreCase(val, "relative")) {
                _.position.position = .Relative;
            } else if (cv_eqlIgnoreCase(val, "absolute")) {
                _.position.position = .Absolute;
            } else if (cv_eqlIgnoreCase(val, "fixed")) {
                _.position.position = .Fixed;
            } else if (cv_eqlIgnoreCase(val, "sticky")) {
                _.position.position = .Sticky;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "top")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.position.top = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "right")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.position.right = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "bottom")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.position.bottom = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "left")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.position.left = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "inset-inline-start")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                _.setInsetSide(mapLogicalSide(.InlineStart, dir, wm), d);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "inset-inline-end")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                _.setInsetSide(mapLogicalSide(.InlineEnd, dir, wm), d);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "inset-block-start")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                _.setInsetSide(mapLogicalSide(.BlockStart, dir, wm), d);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "inset-block-end")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                _.setInsetSide(mapLogicalSide(.BlockEnd, dir, wm), d);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "z-index")) {
            if (cv_eqlIgnoreCase(val, "auto")) {
                _.position.z_index_auto = true;
                _.position.z_index = 0;
            } else if (z := cv_parseI32(val)) {
                _.position.z_index_auto = false;
                _.position.z_index = z;
            }
            return;
        }

        // 8. Margin, Padding, Border (Physical & Logical)
        if (cv_eqlIgnoreCase(prop, "margin-top")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.mpb.margin_top = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "margin-right")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.mpb.margin_right = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "margin-bottom")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.mpb.margin_bottom = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "margin-left")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.mpb.margin_left = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "margin-inline-start")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                _.setMarginSide(mapLogicalSide(.InlineStart, dir, wm), d);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "margin-inline-end")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                _.setMarginSide(mapLogicalSide(.InlineEnd, dir, wm), d);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "margin-block-start")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                _.setMarginSide(mapLogicalSide(.BlockStart, dir, wm), d);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "margin-block-end")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                _.setMarginSide(mapLogicalSide(.BlockEnd, dir, wm), d);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "margin")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) {
                _.mpb.margin_top = d;
                _.mpb.margin_right = d;
                _.mpb.margin_bottom = d;
                _.mpb.margin_left = d;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "padding-top")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) _.setPaddingSide(.Top, px_val);
            return;
        }
        if (cv_eqlIgnoreCase(prop, "padding-right")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) _.setPaddingSide(.Right, px_val);
            return;
        }
        if (cv_eqlIgnoreCase(prop, "padding-bottom")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) _.setPaddingSide(.Bottom, px_val);
            return;
        }
        if (cv_eqlIgnoreCase(prop, "padding-left")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) _.setPaddingSide(.Left, px_val);
            return;
        }
        if (cv_eqlIgnoreCase(prop, "padding-inline-start")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.setPaddingSide(mapLogicalSide(.InlineStart, dir, wm), px_val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "padding-inline-end")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.setPaddingSide(mapLogicalSide(.InlineEnd, dir, wm), px_val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "padding-block-start")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.setPaddingSide(mapLogicalSide(.BlockStart, dir, wm), px_val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "padding-block-end")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.setPaddingSide(mapLogicalSide(.BlockEnd, dir, wm), px_val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "padding")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.setPaddingSide(.Top, px_val);
                _.setPaddingSide(.Right, px_val);
                _.setPaddingSide(.Bottom, px_val);
                _.setPaddingSide(.Left, px_val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-width")) {
            if (px_val := cv_parseBorderWidth(val, ctx, em_px)) {
                _.setBorderWidthSide(.Top, px_val);
                _.setBorderWidthSide(.Right, px_val);
                _.setBorderWidthSide(.Bottom, px_val);
                _.setBorderWidthSide(.Left, px_val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-top-width")) {
            if (px_val := cv_parseBorderWidth(val, ctx, em_px)) _.setBorderWidthSide(.Top, px_val);
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-right-width")) {
            if (px_val := cv_parseBorderWidth(val, ctx, em_px)) _.setBorderWidthSide(.Right, px_val);
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-bottom-width")) {
            if (px_val := cv_parseBorderWidth(val, ctx, em_px)) _.setBorderWidthSide(.Bottom, px_val);
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-left-width")) {
            if (px_val := cv_parseBorderWidth(val, ctx, em_px)) _.setBorderWidthSide(.Left, px_val);
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-inline-start-width")) {
            if (px_val := cv_parseBorderWidth(val, ctx, em_px)) {
                _.setBorderWidthSide(mapLogicalSide(.InlineStart, dir, wm), px_val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-inline-end-width")) {
            if (px_val := cv_parseBorderWidth(val, ctx, em_px)) {
                _.setBorderWidthSide(mapLogicalSide(.InlineEnd, dir, wm), px_val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-block-start-width")) {
            if (px_val := cv_parseBorderWidth(val, ctx, em_px)) {
                _.setBorderWidthSide(mapLogicalSide(.BlockStart, dir, wm), px_val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-block-end-width")) {
            if (px_val := cv_parseBorderWidth(val, ctx, em_px)) {
                _.setBorderWidthSide(mapLogicalSide(.BlockEnd, dir, wm), px_val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-style")) {
            if (bs := cv_parseBorderStyle(val)) {
                _.mpb.border_top_style = bs;
                _.mpb.border_right_style = bs;
                _.mpb.border_bottom_style = bs;
                _.mpb.border_left_style = bs;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-color")) {
            if (c := cv_parseColor(val, _.inherited_text.color)) {
                _.mpb.border_top_color = c;
                _.mpb.border_right_color = c;
                _.mpb.border_bottom_color = c;
                _.mpb.border_left_color = c;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-top-color")) {
            if (c := cv_parseColor(val, _.inherited_text.color)) _.mpb.border_top_color = c;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-right-color")) {
            if (c := cv_parseColor(val, _.inherited_text.color)) _.mpb.border_right_color = c;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-bottom-color")) {
            if (c := cv_parseColor(val, _.inherited_text.color)) _.mpb.border_bottom_color = c;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-left-color")) {
            if (c := cv_parseColor(val, _.inherited_text.color)) _.mpb.border_left_color = c;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "border-radius")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) _.mpb.border_radius_px = px_val;
            return;
        }

        // 9. FlexGridStyle
        if (cv_eqlIgnoreCase(prop, "flex-direction")) {
            if (cv_eqlIgnoreCase(val, "row")) {
                _.flex_grid.flex_direction = .Row;
            } else if (cv_eqlIgnoreCase(val, "row-reverse")) {
                _.flex_grid.flex_direction = .RowReverse;
            } else if (cv_eqlIgnoreCase(val, "column")) {
                _.flex_grid.flex_direction = .Column;
            } else if (cv_eqlIgnoreCase(val, "column-reverse")) {
                _.flex_grid.flex_direction = .ColumnReverse;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "flex-wrap")) {
            if (cv_eqlIgnoreCase(val, "nowrap")) {
                _.flex_grid.flex_wrap = .NoWrap;
            } else if (cv_eqlIgnoreCase(val, "wrap")) {
                _.flex_grid.flex_wrap = .Wrap;
            } else if (cv_eqlIgnoreCase(val, "wrap-reverse")) {
                _.flex_grid.flex_wrap = .WrapReverse;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "justify-content")) {
            if (al := cv_parseAlign(val)) _.flex_grid.justify_content = al;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "align-items")) {
            if (al := cv_parseAlign(val)) _.flex_grid.align_items = al;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "align-self")) {
            if (al := cv_parseAlign(val)) _.flex_grid.align_self = al;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "flex-grow")) {
            if (fg := cv_parseF32(val)) {
                if (fg >= 0.0) _.flex_grid.flex_grow = fg;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "flex-shrink")) {
            if (fs := cv_parseF32(val)) {
                if (fs >= 0.0) _.flex_grid.flex_shrink = fs;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "flex-basis")) {
            if (d := cv_parseDimValue(val, ctx, em_px)) _.flex_grid.flex_basis = d;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "order")) {
            if (ord := cv_parseI32(val)) _.flex_grid.order = ord;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "gap")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.flex_grid.row_gap_px = px_val;
                _.flex_grid.column_gap_px = px_val;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "row-gap")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) _.flex_grid.row_gap_px = px_val;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "column-gap")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) _.flex_grid.column_gap_px = px_val;
            return;
        }

        // 10. BackgroundEffects
        if (cv_eqlIgnoreCase(prop, "background-color")) {
            if (c := cv_parseColor(val, _.inherited_text.color)) {
                _.effects.background_color = c;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "opacity")) {
            if (op := cv_parseF32(val)) {
                let clamped = op;
                if (clamped < 0.0) clamped = 0.0;
                if (clamped > 1.0) clamped = 1.0;
                _.effects.opacity = clamped;
            }
            return;
        }

        // 11. TextExtra (text-transform, unicode-bidi, vertical-align, text-decoration*, word-break, overflow-wrap, text-overflow)
        if (cv_eqlIgnoreCase(prop, "text-transform")) {
            if (tt := cv_parseTextTransform(val)) _.text_extra.text_transform = tt;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "unicode-bidi")) {
            if (ub := cv_parseUnicodeBidi(val)) _.text_extra.unicode_bidi = ub;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "vertical-align")) {
            if (cv_eqlIgnoreCase(val, "baseline")) {
                _.text_extra.vertical_align = .Baseline;
                _.text_extra.vertical_align_px = 0.0;
            } else if (cv_eqlIgnoreCase(val, "sub")) {
                _.text_extra.vertical_align = .Sub;
            } else if (cv_eqlIgnoreCase(val, "super")) {
                _.text_extra.vertical_align = .Super;
            } else if (cv_eqlIgnoreCase(val, "top")) {
                _.text_extra.vertical_align = .Top;
            } else if (cv_eqlIgnoreCase(val, "text-top")) {
                _.text_extra.vertical_align = .TextTop;
            } else if (cv_eqlIgnoreCase(val, "middle")) {
                _.text_extra.vertical_align = .Middle;
            } else if (cv_eqlIgnoreCase(val, "bottom")) {
                _.text_extra.vertical_align = .Bottom;
            } else if (cv_eqlIgnoreCase(val, "text-bottom")) {
                _.text_extra.vertical_align = .TextBottom;
            } else if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.text_extra.vertical_align = .Length;
                _.text_extra.vertical_align_px = px_val;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "text-decoration-line")) {
            if (cv_eqlIgnoreCase(val, "none")) {
                _.text_extra.text_decoration_line = TEXT_DECORATION_NONE;
                return;
            }
            let mask: u8 = TEXT_DECORATION_NONE;
            let ti: usize = 0;
            while (ti < val.len) {
                while (ti < val.len && cv_isSpace(val[ti])) : (ti += 1) {}
                const ts = ti;
                while (ti < val.len && !cv_isSpace(val[ti])) : (ti += 1) {}
                if (ti > ts) {
                    const tok = val[ts..ti];
                    if (cv_eqlIgnoreCase(tok, "underline")) mask |= TEXT_DECORATION_UNDERLINE;
                    else if (cv_eqlIgnoreCase(tok, "overline")) mask |= TEXT_DECORATION_OVERLINE;
                    else if (cv_eqlIgnoreCase(tok, "line-through")) mask |= TEXT_DECORATION_LINE_THROUGH;
                }
            }
            _.text_extra.text_decoration_line = mask;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "text-decoration-style")) {
            if (tds := cv_parseTextDecorationStyle(val)) _.text_extra.text_decoration_style = tds;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "text-decoration-color")) {
            if (c := cv_parseColor(val, _.inherited_text.color)) _.text_extra.text_decoration_color = c;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "text-decoration")) {
            let line_mask: u8 = TEXT_DECORATION_NONE;
            let saw_line = false;
            let ti: usize = 0;
            let p_depth: i32 = 0;
            while (ti < val.len) {
                while (ti < val.len && cv_isSpace(val[ti])) : (ti += 1) {}
                const ts = ti;
                while (ti < val.len) : (ti += 1) {
                    if (val[ti] == '(') {
                        p_depth += 1;
                    } else if (val[ti] == ')') {
                        if (p_depth > 0) p_depth -= 1;
                    } else if (p_depth == 0 && cv_isSpace(val[ti])) {
                        break;
                    }
                }
                if (ti > ts) {
                    const tok = val[ts..ti];
                    if (cv_eqlIgnoreCase(tok, "none")) {
                        line_mask = TEXT_DECORATION_NONE;
                        saw_line = true;
                    } else if (cv_eqlIgnoreCase(tok, "underline")) {
                        line_mask |= TEXT_DECORATION_UNDERLINE;
                        saw_line = true;
                    } else if (cv_eqlIgnoreCase(tok, "overline")) {
                        line_mask |= TEXT_DECORATION_OVERLINE;
                        saw_line = true;
                    } else if (cv_eqlIgnoreCase(tok, "line-through")) {
                        line_mask |= TEXT_DECORATION_LINE_THROUGH;
                        saw_line = true;
                    } else if (tds := cv_parseTextDecorationStyle(tok)) {
                        _.text_extra.text_decoration_style = tds;
                    } else if (c := cv_parseColor(tok, _.inherited_text.color)) {
                        _.text_extra.text_decoration_color = c;
                    }
                }
            }
            if (saw_line) _.text_extra.text_decoration_line = line_mask;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "word-break")) {
            if (wb := cv_parseWordBreak(val)) _.text_extra.word_break = wb;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "overflow-wrap") || cv_eqlIgnoreCase(prop, "word-wrap")) {
            if (ow := cv_parseOverflowWrap(val)) _.text_extra.overflow_wrap = ow;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "text-overflow")) {
            if (cv_eqlIgnoreCase(val, "ellipsis")) {
                _.text_extra.text_overflow = .Ellipsis;
            } else if (cv_eqlIgnoreCase(val, "clip")) {
                _.text_extra.text_overflow = .Clip;
            }
            return;
        }

        // 12. VisualEffects (mix-blend-mode, isolation, filter, backdrop-filter, clip-path, mask, transform, box-shadow, outline*, pointer-events, cursor)
        if (cv_eqlIgnoreCase(prop, "mix-blend-mode")) {
            if (mb := cv_parseMixBlendMode(val)) _.visual.mix_blend_mode = mb;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "isolation")) {
            if (cv_eqlIgnoreCase(val, "isolate")) {
                _.visual.isolation = .Isolate;
            } else if (cv_eqlIgnoreCase(val, "auto")) {
                _.visual.isolation = .Auto;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "filter") || cv_eqlIgnoreCase(prop, "backdrop-filter")) {
            if (cv_eqlIgnoreCase(val, "none")) {
                _.visual.has_filter_effect = false;
                _.visual.establishes_filter_containing_block = false;
            } else {
                _.visual.has_filter_effect = true;
                _.visual.establishes_filter_containing_block = true;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "clip-path")) {
            _.visual.has_clip_path = !cv_eqlIgnoreCase(val, "none");
            return;
        }
        if (cv_eqlIgnoreCase(prop, "mask") || cv_eqlIgnoreCase(prop, "-webkit-mask") || cv_eqlIgnoreCase(prop, "mask-image")) {
            _.visual.has_mask = !cv_eqlIgnoreCase(val, "none");
            return;
        }
        if (cv_eqlIgnoreCase(prop, "transform")) {
            if (cv_eqlIgnoreCase(val, "none")) {
                const id_mat: [6]f32 = [1.0, 0.0, 0.0, 1.0, 0.0, 0.0];
                _.visual.transform_matrix = id_mat;
                _.visual.has_transform = false;
                _.visual.establishes_transform_containing_block = false;
            } else {
                const tp = cv_parseTransform2D(val, ctx, em_px);
                if (tp.valid) {
                    _.visual.transform_matrix = tp.matrix;
                    _.visual.has_transform = true;
                    _.visual.establishes_transform_containing_block = true;
                }
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "box-shadow")) {
            const bs = cv_parseBoxShadow(val, ctx, em_px);
            _.visual.box_shadow_count = bs.count;
            _.visual.box_shadow_blur = bs.max_blur;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "outline-width")) {
            if (px_val := cv_parseBorderWidth(val, ctx, em_px)) _.visual.outline_width_px = px_val;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "outline-style")) {
            if (os := cv_parseBorderStyle(val)) _.visual.outline_style = os;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "outline-color")) {
            if (c := cv_parseColor(val, _.inherited_text.color)) _.visual.outline_color = c;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "outline-offset")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) _.visual.outline_offset_px = px_val;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "outline")) {
            if (cv_eqlIgnoreCase(val, "none") || cv_eqlIgnoreCase(val, "0")) {
                _.visual.outline_width_px = 0.0;
                _.visual.outline_style = .None;
                return;
            }
            let ti: usize = 0;
            let p_depth: i32 = 0;
            while (ti < val.len) {
                while (ti < val.len && cv_isSpace(val[ti])) : (ti += 1) {}
                const ts = ti;
                while (ti < val.len) : (ti += 1) {
                    if (val[ti] == '(') {
                        p_depth += 1;
                    } else if (val[ti] == ')') {
                        if (p_depth > 0) p_depth -= 1;
                    } else if (p_depth == 0 && cv_isSpace(val[ti])) {
                        break;
                    }
                }
                if (ti > ts) {
                    const tok = val[ts..ti];
                    if (os := cv_parseBorderStyle(tok)) {
                        _.visual.outline_style = os;
                    } else if (ow := cv_parseBorderWidth(tok, ctx, em_px)) {
                        _.visual.outline_width_px = ow;
                    } else if (oc := cv_parseColor(tok, _.inherited_text.color)) {
                        _.visual.outline_color = oc;
                    }
                }
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "pointer-events")) {
            _.visual.pointer_events_none = cv_eqlIgnoreCase(val, "none");
            return;
        }
        if (cv_eqlIgnoreCase(prop, "cursor")) {
            if (ck := cv_parseCursor(val)) _.visual.cursor_kind = ck;
            return;
        }

        // 13. ContainmentStyle (aspect-ratio, contain, will-change, scrollbar-width, scrollbar-gutter)
        if (cv_eqlIgnoreCase(prop, "aspect-ratio")) {
            if (cv_eqlIgnoreCase(val, "auto")) {
                _.containment.aspect_ratio = null;
            } else if (ar := cv_parseAspectRatio(val)) {
                _.containment.aspect_ratio = ar;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "contain")) {
            _.containment.contain_layout = false;
            _.containment.contain_paint = false;
            _.containment.contain_size = false;
            _.containment.contain_style = false;
            if (cv_eqlIgnoreCase(val, "none")) return;
            let ti: usize = 0;
            while (ti < val.len) {
                while (ti < val.len && cv_isSpace(val[ti])) : (ti += 1) {}
                const ts = ti;
                while (ti < val.len && !cv_isSpace(val[ti])) : (ti += 1) {}
                if (ti > ts) {
                    const tok = val[ts..ti];
                    if (cv_eqlIgnoreCase(tok, "strict")) {
                        _.containment.contain_size = true;
                        _.containment.contain_layout = true;
                        _.containment.contain_style = true;
                        _.containment.contain_paint = true;
                    } else if (cv_eqlIgnoreCase(tok, "content")) {
                        _.containment.contain_layout = true;
                        _.containment.contain_style = true;
                        _.containment.contain_paint = true;
                    } else if (cv_eqlIgnoreCase(tok, "layout")) {
                        _.containment.contain_layout = true;
                    } else if (cv_eqlIgnoreCase(tok, "paint")) {
                        _.containment.contain_paint = true;
                    } else if (cv_eqlIgnoreCase(tok, "size") || cv_eqlIgnoreCase(tok, "inline-size")) {
                        _.containment.contain_size = true;
                    } else if (cv_eqlIgnoreCase(tok, "style")) {
                        _.containment.contain_style = true;
                    }
                }
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "will-change")) {
            _.containment.will_change_containment = false;
            _.containment.will_change_position = false;
            _.containment.will_change_stacking_context = false;
            if (cv_eqlIgnoreCase(val, "auto")) return;
            let ti: usize = 0;
            while (ti < val.len) {
                while (ti < val.len && (cv_isSpace(val[ti]) || val[ti] == ',')) : (ti += 1) {}
                const ts = ti;
                while (ti < val.len && !cv_isSpace(val[ti]) && val[ti] != ',') : (ti += 1) {}
                if (ti > ts) {
                    const tok = val[ts..ti];
                    if (cv_eqlIgnoreCase(tok, "contain")) {
                        _.containment.will_change_containment = true;
                        _.containment.will_change_stacking_context = true;
                    } else if (cv_eqlIgnoreCase(tok, "transform") ||
                        cv_eqlIgnoreCase(tok, "filter") ||
                        cv_eqlIgnoreCase(tok, "backdrop-filter") ||
                        cv_eqlIgnoreCase(tok, "perspective"))
                    {
                        _.containment.will_change_containment = true;
                        _.containment.will_change_stacking_context = true;
                    } else if (cv_eqlIgnoreCase(tok, "opacity") ||
                        cv_eqlIgnoreCase(tok, "clip-path") ||
                        cv_eqlIgnoreCase(tok, "mask") ||
                        cv_eqlIgnoreCase(tok, "mix-blend-mode") ||
                        cv_eqlIgnoreCase(tok, "isolation") ||
                        cv_eqlIgnoreCase(tok, "z-index"))
                    {
                        _.containment.will_change_stacking_context = true;
                    } else if (cv_eqlIgnoreCase(tok, "position") ||
                        cv_eqlIgnoreCase(tok, "top") ||
                        cv_eqlIgnoreCase(tok, "right") ||
                        cv_eqlIgnoreCase(tok, "bottom") ||
                        cv_eqlIgnoreCase(tok, "left"))
                    {
                        _.containment.will_change_position = true;
                    }
                }
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "scrollbar-width")) {
            if (cv_eqlIgnoreCase(val, "auto")) {
                _.containment.scrollbar_width = .Auto;
            } else if (cv_eqlIgnoreCase(val, "thin")) {
                _.containment.scrollbar_width = .Thin;
            } else if (cv_eqlIgnoreCase(val, "none")) {
                _.containment.scrollbar_width = .None;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "scrollbar-gutter")) {
            _.containment.scrollbar_gutter_stable = cv_startsWithIgnoreCase(val, "stable");
            return;
        }

        // 14. GridExtra (grid-template-columns, grid-template-rows, grid-auto-flow)
        if (cv_eqlIgnoreCase(prop, "grid-template-columns")) {
            _.grid_extra.grid_template_columns_raw = val;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "grid-template-rows")) {
            _.grid_extra.grid_template_rows_raw = val;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "grid-auto-flow")) {
            let is_col = false;
            let is_dense = false;
            let ti: usize = 0;
            while (ti < val.len) {
                while (ti < val.len && cv_isSpace(val[ti])) : (ti += 1) {}
                const ts = ti;
                while (ti < val.len && !cv_isSpace(val[ti])) : (ti += 1) {}
                if (ti > ts) {
                    const tok = val[ts..ti];
                    if (cv_eqlIgnoreCase(tok, "column")) is_col = true;
                    else if (cv_eqlIgnoreCase(tok, "dense")) is_dense = true;
                }
            }
            _.flex_grid.grid_auto_flow_column = is_col;
            if (is_col && is_dense) {
                _.grid_extra.grid_auto_flow = .ColumnDense;
            } else if (is_col) {
                _.grid_extra.grid_auto_flow = .Column;
            } else if (is_dense) {
                _.grid_extra.grid_auto_flow = .RowDense;
            } else {
                _.grid_extra.grid_auto_flow = .Row;
            }
            return;
        }

        // 15. GeneratedContentStyle (content, counter-reset, counter-increment)
        if (cv_eqlIgnoreCase(prop, "content")) {
            if (cv_eqlIgnoreCase(val, "normal")) {
                _.generated.content_kind = .Normal;
                _.generated.setContentStr("");
            } else if (cv_eqlIgnoreCase(val, "none")) {
                _.generated.content_kind = .None;
                _.generated.setContentStr("");
            } else if (val.len >= 2 && ((val[0] == '"' && val[val.len - 1] == '"') || (val[0] == '\'' && val[val.len - 1] == '\''))) {
                _.generated.content_kind = .String;
                _.generated.setContentStr(val[1..val.len - 1]);
            } else {
                _.generated.content_kind = .String;
                _.generated.setContentStr(val);
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "counter-reset")) {
            _.generated.counter_reset_raw = val;
            return;
        }
        if (cv_eqlIgnoreCase(prop, "counter-increment")) {
            _.generated.counter_increment_raw = val;
            return;
        }
    }
}
