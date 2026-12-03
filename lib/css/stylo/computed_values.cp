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

/// Resolve a CSS length string into pixels using `ctx` and `font_size_px`.
/// Supports px, em, rem, vw, vh, vmin, vmax, ch, pt, pc, in, cm, mm, cqw, cqh, and unitless 0.
pub fn resolveLengthPx(raw: []const u8, ctx: *const StyleContext, font_size_px: f32): f32? {
    const t = cv_trim(raw);
    if (t.len == 0) return null;
    let used: usize = 0;
    const num_opt = cv_parseNumberPrefix(t, &used);
    if (num := num_opt) {
        const unit = cv_trim(t[used..]);
        if (unit.len == 0) {
            if (num == 0.0) return 0.0;
            return null;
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
        if (cv_eqlIgnoreCase(unit, "ch")) return num * font_size_px * 0.5;
        if (cv_eqlIgnoreCase(unit, "pt")) return num * (96.0 / 72.0);
        if (cv_eqlIgnoreCase(unit, "pc")) return num * 16.0;
        if (cv_eqlIgnoreCase(unit, "in")) return num * 96.0;
        if (cv_eqlIgnoreCase(unit, "cm")) return num * (96.0 / 2.54);
        if (cv_eqlIgnoreCase(unit, "mm")) return num * (96.0 / 25.4);
        if (cv_eqlIgnoreCase(unit, "cqw")) return num * ctx.container_w / 100.0;
        if (cv_eqlIgnoreCase(unit, "cqh")) return num * ctx.container_h / 100.0;
        return null;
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

fn cv_parseColor(raw: []const u8, current_color: RgbaColor): RgbaColor? {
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
    if (cv_eqlIgnoreCase(t, "cyan")) return RgbaColor.rgba(0, 255, 255, 255);
    if (cv_eqlIgnoreCase(t, "magenta")) return RgbaColor.rgba(255, 0, 255, 255);
    if (cv_eqlIgnoreCase(t, "gray") || cv_eqlIgnoreCase(t, "grey")) return RgbaColor.rgba(128, 128, 128, 255);
    if (cv_eqlIgnoreCase(t, "orange")) return RgbaColor.rgba(255, 165, 0, 255);
    if (cv_eqlIgnoreCase(t, "purple")) return RgbaColor.rgba(128, 0, 128, 255);
    if (cv_eqlIgnoreCase(t, "navy")) return RgbaColor.rgba(0, 0, 128, 255);
    if (cv_eqlIgnoreCase(t, "silver")) return RgbaColor.rgba(192, 192, 192, 255);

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

    // rgb(...) / rgba(...)
    let inner: []const u8 = "";
    if (t.len > 5 && cv_eqlIgnoreCase(t[0..4], "rgb(") && t[t.len - 1] == ')') {
        inner = t[4..t.len - 1];
    } else if (t.len > 6 && cv_eqlIgnoreCase(t[0..5], "rgba(") && t[t.len - 1] == ')') {
        inner = t[5..t.len - 1];
    } else {
        return null;
    }

    let parts: [4]f32 = [0.0, 0.0, 0.0, 1.0];
    let count: usize = 0;
    let i: usize = 0;
    while (i < inner.len && count < 4) {
        while (i < inner.len && (cv_isSpace(inner[i]) || inner[i] == ',' || inner[i] == '/')) : (i += 1) {}
        const start = i;
        while (i < inner.len && !cv_isSpace(inner[i]) && inner[i] != ',' && inner[i] != '/') : (i += 1) {}
        if (i > start) {
            const fopt = cv_parseF32(inner[start..i]);
            if (fv := fopt) {
                parts[count] = fv;
                count += 1;
            } else {
                return null;
            }
        }
    }
    if (count < 3) return null;
    const a_u8 = if (count >= 4) cv_clampU8(parts[3] * 255.0) else @as(u8, 255);
    return RgbaColor.rgba(cv_clampU8(parts[0]), cv_clampU8(parts[1]), cv_clampU8(parts[2]), a_u8);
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
    if (cv_eqlIgnoreCase(prop, "visibility")) return true;
    if (cv_eqlIgnoreCase(prop, "direction")) return true;
    if (cv_eqlIgnoreCase(prop, "writing-mode")) return true;
    if (cv_eqlIgnoreCase(prop, "border-collapse")) return true;
    if (cv_eqlIgnoreCase(prop, "border-spacing")) return true;
    if (cv_eqlIgnoreCase(prop, "caption-side")) return true;
    if (cv_eqlIgnoreCase(prop, "empty-cells")) return true;
    if (cv_eqlIgnoreCase(prop, "list-style-type")) return true;
    if (cv_eqlIgnoreCase(prop, "list-style-position")) return true;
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

    static fn initial(): ComputedValues {
        return ComputedValues{}
    }

    /// Create child ComputedValues by copying all Inherited structs from `parent`
    /// while resetting all Reset structs to their CSS initial values.
    static fn inheritFrom(parent: *const ComputedValues): ComputedValues {
        let out = ComputedValues{}
        out.inherited_font = parent.inherited_font;
        out.inherited_text = parent.inherited_text;
        out.inherited_box = parent.inherited_box;
        out.inherited_table = parent.inherited_table;
        out.inherited_list = parent.inherited_list;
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
        } else if (cv_eqlIgnoreCase(prop, "word-spacing")) {
            _.inherited_text.word_spacing_px = src.inherited_text.word_spacing_px;
        } else if (cv_eqlIgnoreCase(prop, "text-indent")) {
            _.inherited_text.text_indent_px = src.inherited_text.text_indent_px;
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
            } else if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.inherited_text.letter_spacing_px = px_val;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "word-spacing")) {
            if (cv_eqlIgnoreCase(val, "normal")) {
                _.inherited_text.word_spacing_px = 0.0;
            } else if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.inherited_text.word_spacing_px = px_val;
            }
            return;
        }
        if (cv_eqlIgnoreCase(prop, "text-indent")) {
            if (px_val := resolveLengthPx(val, ctx, em_px)) {
                _.inherited_text.text_indent_px = px_val;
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
    }
}
