// Origin: Ported from _ref/blood/pkg/ui/terminal/render.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Self-contained GPU terminal render snapshot interfaces (`TerminalRenderGrid`,
// `TerminalRenderCell`, `TerminalRenderRow`, `TerminalCellRun`, `TerminalBgSpan`),
// terminal palette & sRGB/contrast helpers, selection/search span math, UCD 16.0.0 color emoji
// tables, and UAX #9 BiDi row mapping reusing `packages/@cap/ui/src/tokens/types.cp`.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { decodeUtf8Lossy, encodeUtf8 } from "cap:unicode";
import {
    Color, FACE_BOLD, FACE_MONO, FACE_REGULAR, FACE_SEMIBOLD, ThemeKind, clamp01, isFiniteF32,
    srgbU8ToLinearF32,
} from "../gpu/abi.cp";
import {
    ATTR_BLINK, ATTR_BOLD, ATTR_DIM, ATTR_HIDDEN, ATTR_ITALIC, ATTR_OVERLINE, ATTR_REVERSE, ATTR_STRIKE,
    ATTR_UNDERLINE, BIDI_AL, BIDI_AN, BIDI_L, BIDI_R, BIDI_WS, WidthMethod, bidiClass, bidiPackClass,
    bidiReorderByLevels, bidiResolveImplicitInPlace, clusterEndBounded, strWidthRangeWith,
} from "../tokens/types.cp";
import { UnderlineStyle, cellArtLightThickness } from "./cellArt.cp";
import { LineSize, TermRgb, lineSizeEffectiveCols } from "./glyphRaster.cp";
import { CellMetrics } from "./kittyMediaPlace.cp";

// --- Constants ---

pub const RN_SAFE_CELL_W: f32 = 8.4;
pub const RN_SAFE_CELL_H: f32 = 18.0;
pub const RN_SAFE_FONT_PT: f32 = 13.0;
pub const RN_BAR_WIDTH: f32 = 2.0;
pub const RN_UNDERLINE_THICKNESS: f32 = 2.0;
pub const RN_HOLLOW_BORDER_W: f32 = 1.5;
pub const RN_IME_PREEDIT_ALPHA: f32 = 0.92;
pub const RN_MIN_THUMB_H: f32 = 24.0;
pub const RN_BIDI_RTL_MIN_CP: u32 = 0x0590;

// --- Terminal Color, Palette, Theme & sRGB Contrast Helpers ---

pub enum TermColorKind: u8 {
    Default = 0,
    Indexed = 1,
    Rgb = 2,
}

pub struct TermColor {
    kind: TermColorKind = TermColorKind.Default,
    index: u8 = 0,
    rgb: TermRgb = TermRgb{},

    static fn defaultColor(): TermColor { return TermColor{}; }
    static fn indexed(idx: u8): TermColor { return TermColor{ kind: TermColorKind.Indexed, index: idx }; }
    static fn fromRgb(r: u8, g: u8, b: u8): TermColor {
        return TermColor{ kind: TermColorKind.Rgb, rgb: TermRgb.init(r, g, b) };
    }
    static fn fromTermRgb(c: TermRgb): TermColor { return TermColor{ kind: TermColorKind.Rgb, rgb: c }; }

    fn isDefault(): bool { return _.kind == TermColorKind.Default; }

    fn eql(other: TermColor): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == TermColorKind.Indexed) return _.index == other.index;
        if (_.kind == TermColorKind.Rgb) return _.rgb.eql(other.rgb);
        return true;
    }
}

/// 256-entry terminal palette + foreground/background/cursor defaults & overrides.
pub struct TermPalette {
    fg: TermRgb = TermRgb.fromHex(0xE6E7EB),
    bg: TermRgb = TermRgb.fromHex(0x111318),
    cursor: TermRgb = TermRgb.fromHex(0xE6E7EB),
    bg_override: TermRgb? = null,
    ansi: [16]TermRgb,

    static fn darkDefault(): TermPalette {
        return TermPalette{
            fg: TermRgb.fromHex(0xE6E7EB),
            bg: TermRgb.fromHex(0x111318),
            cursor: TermRgb.fromHex(0xF0525F),
            bg_override: null,
            ansi: [
                TermRgb.fromHex(0x18181B), TermRgb.fromHex(0xEF4444), TermRgb.fromHex(0x22C55E), TermRgb.fromHex(0xEAB308),
                TermRgb.fromHex(0x3B82F6), TermRgb.fromHex(0xA855F7), TermRgb.fromHex(0x06B6D4), TermRgb.fromHex(0xE4E4E7),
                TermRgb.fromHex(0x52525B), TermRgb.fromHex(0xF87171), TermRgb.fromHex(0x4ADE80), TermRgb.fromHex(0xFACC15),
                TermRgb.fromHex(0x60A5FA), TermRgb.fromHex(0xC084FC), TermRgb.fromHex(0x22D3EE), TermRgb.fromHex(0xFFFFFF),
            ],
        };
    }

    static fn lightDefault(): TermPalette {
        return TermPalette{
            fg: TermRgb.fromHex(0x18181B),
            bg: TermRgb.fromHex(0xFAFAFA),
            cursor: TermRgb.fromHex(0xC41E3A),
            bg_override: null,
            ansi: [
                TermRgb.fromHex(0x27272A), TermRgb.fromHex(0xDC2626), TermRgb.fromHex(0x16A34A), TermRgb.fromHex(0xCA8A04),
                TermRgb.fromHex(0x2563EB), TermRgb.fromHex(0x9333EA), TermRgb.fromHex(0x0891B2), TermRgb.fromHex(0xD4D4D8),
                TermRgb.fromHex(0x71717A), TermRgb.fromHex(0xEF4444), TermRgb.fromHex(0x22C55E), TermRgb.fromHex(0xEAB308),
                TermRgb.fromHex(0x3B82F6), TermRgb.fromHex(0xA855F7), TermRgb.fromHex(0x06B6D4), TermRgb.fromHex(0xF4F4F5),
            ],
        };
    }

    fn getIndexed(idx: u8): TermRgb {
        if (idx < 16) return _.ansi[idx as usize];
        if (idx >= 232) {
            const v: u8 = (8 + ((idx - 232) as u32) * 10) as u8;
            return TermRgb.init(v, v, v);
        }
        const c: u32 = (idx - 16) as u32;
        const ri = c / 36;
        const gi = (c / 6) % 6;
        const bi = c % 6;
        const r: u8 = if (ri == 0) 0 else ((55 + ri * 40) as u8);
        const g: u8 = if (gi == 0) 0 else ((55 + gi * 40) as u8);
        const b: u8 = if (bi == 0) 0 else ((55 + bi * 40) as u8);
        return TermRgb.init(r, g, b);
    }
}

/// Terminal theme tokens for selection, search matches, links, cursor, and prompt marks.
pub struct TermTheme {
    fg: TermRgb = TermRgb.fromHex(0xE6E7EB),
    bg: TermRgb = TermRgb.fromHex(0x111318),
    cursor: TermRgb = TermRgb.fromHex(0xF0525F),
    cursor_text: TermRgb = TermRgb.fromHex(0x111318),
    selection_bg: TermRgb = TermRgb.fromHex(0x3B82F6),
    selection_alpha: f32 = 0.34,
    match_bg: TermRgb = TermRgb.fromHex(0xEAB308),
    active_match_bg: TermRgb = TermRgb.fromHex(0xF97316),
    link_color: TermRgb = TermRgb.fromHex(0x60A5FA),
    ansi: [16]TermRgb,

    static fn dark(): TermTheme {
        const pal = TermPalette.darkDefault();
        return TermTheme{
            fg: pal.fg,
            bg: pal.bg,
            cursor: pal.cursor,
            cursor_text: pal.bg,
            selection_bg: TermRgb.fromHex(0x3B82F6),
            selection_alpha: 0.34,
            match_bg: TermRgb.fromHex(0xEAB308),
            active_match_bg: TermRgb.fromHex(0xF97316),
            link_color: TermRgb.fromHex(0x60A5FA),
            ansi: pal.ansi,
        };
    }

    static fn light(): TermTheme {
        const pal = TermPalette.lightDefault();
        return TermTheme{
            fg: pal.fg,
            bg: pal.bg,
            cursor: pal.cursor,
            cursor_text: pal.bg,
            selection_bg: TermRgb.fromHex(0x2563EB),
            selection_alpha: 0.24,
            match_bg: TermRgb.fromHex(0xFACC15),
            active_match_bg: TermRgb.fromHex(0xEA580C),
            link_color: TermRgb.fromHex(0x2563EB),
            ansi: pal.ansi,
        };
    }
}

@inline
pub fn srgbToUi(c: TermRgb, alpha: f32): Color { return Color.srgb(c.r, c.g, c.b, clamp01(alpha)); }

pub fn srgbLuminance(c: TermRgb): f32 {
    const r = srgbU8ToLinearF32(c.r);
    const g = srgbU8ToLinearF32(c.g);
    const b = srgbU8ToLinearF32(c.b);
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

pub fn srgbContrastRatio(a: TermRgb, b: TermRgb): f32 {
    const la = srgbLuminance(a);
    const lb = srgbLuminance(b);
    const hi = if (la > lb) la else lb;
    const lo = if (la < lb) la else lb;
    return (hi + 0.05) / (lo + 0.05);
}

fn mixDimChannelU8(a: u8, b: u8): u8 { return ((((a as u32) * 158) + ((b as u32) * 97) + 127) / 255) as u8; }

pub fn srgbDimToward(fg: TermRgb, bg: TermRgb): TermRgb {
    return TermRgb.init(mixDimChannelU8(fg.r, bg.r), mixDimChannelU8(fg.g, bg.g), mixDimChannelU8(fg.b, bg.b));
}

pub fn ensureMinContrast(fg: TermRgb, bg: TermRgb, min_contrast: f32): TermRgb {
    if (!(min_contrast > 1.0) || srgbContrastRatio(fg, bg) >= min_contrast) return fg;
    const target: TermRgb = if (srgbLuminance(bg) < 0.20) TermRgb.init(255, 255, 255) else TermRgb.init(0, 0, 0);
    let lo: f32 = 0.0;
    let hi: f32 = 1.0;
    let best = target;
    let step: usize = 0;
    while (step < 8) : (step += 1) {
        const mid = (lo + hi) * 0.5;
        const cand = TermRgb.init(
            (((fg.r as f32) * (1.0 - mid) + (target.r as f32) * mid + 0.5) as u8),
            (((fg.g as f32) * (1.0 - mid) + (target.g as f32) * mid + 0.5) as u8),
            (((fg.b as f32) * (1.0 - mid) + (target.b as f32) * mid + 0.5) as u8),
        );
        if (srgbContrastRatio(cand, bg) >= min_contrast) {
            best = cand;
            hi = mid;
        } else { lo = mid; }
    }
    return best;
}

pub fn srgbAppearance(ground: TermRgb): ThemeKind {
    return if (srgbLuminance(ground) < 0.20) ThemeKind.Dark else ThemeKind.Light;
}

// --- Self-Contained Terminal Render Snapshot Interfaces ---

/// Cell SGR styling attributes and colors.
pub struct TermCellStyle {
    attrs: u16 = 0,
    underline: UnderlineStyle = UnderlineStyle.None,
    fg: TermColor = TermColor{},
    bg: TermColor = TermColor{},
    underline_color: TermColor = TermColor{},

    fn hasAttr(flag: u16): bool { return (_.attrs & flag) != 0; }

    fn eql(other: TermCellStyle): bool {
        return _.attrs == other.attrs && _.underline == other.underline
            && _.fg.eql(other.fg) && _.bg.eql(other.bg) && _.underline_color.eql(other.underline_color);
    }
}

/// One cell in a `TerminalRenderGrid` (for direct cell-based snapshot construction).
pub struct TerminalRenderCell {
    cp: u32 = 0x20,
    width: u8 = 1,
    style: TermCellStyle = TermCellStyle{},
    is_wide_tail: bool = false,
}

/// Coalesced horizontal background run `[start_col, end_col)`.
pub struct TerminalBgSpan {
    start_col: u64 = 0,
    end_col: u64 = 0,
    color: TermColor = TermColor{},
}

/// Coalesced text run `[start_col, end_col)` sharing uniform `style`.
/// `pinned = false` for pure narrow ASCII; `pinned = true` for multi-byte / wide / cell-art clusters.
pub struct TerminalCellRun {
    start_col: u64 = 0,
    end_col: u64 = 0,
    pinned: bool = false,
    style: TermCellStyle = TermCellStyle{},
    text: OwnedBytes,

    static fn init(alloc: std.mem.Allocator, start_col: u64, end_col: u64, pinned: bool, style: TermCellStyle): TerminalCellRun {
        return TerminalCellRun{
            start_col: start_col,
            end_col: end_col,
            pinned: pinned,
            style: style,
            text: OwnedBytes.init(alloc),
        };
    }

    fn textSlice(): []const u8 { return _.text.asSlice(); }

    fn deinit(*_) { _.text.deinit(); }

    ~init() { _.deinit(); }
}

/// One rendered viewport row containing coalesced `bg_spans` and `runs`.
pub struct TerminalRenderRow {
    alloc: std.mem.Allocator,
    line_size: LineSize = LineSize.Single,
    wrapped: bool = false,
    bg_spans: ManagedVec<TerminalBgSpan>,
    runs: ManagedVec<TerminalCellRun>,

    static fn init(alloc: std.mem.Allocator): TerminalRenderRow {
        return TerminalRenderRow{
            alloc: alloc,
            bg_spans: ManagedVec<TerminalBgSpan>.init(alloc),
            runs: ManagedVec<TerminalCellRun>.init(alloc),
        };
    }

    fn clearRuns(*_) {
        let rs = _.runs.asMutSlice();
        let i: usize = 0;
        while (i < rs.len) : (i += 1) { rs[i].deinit(); }
        _.runs.clearRetainingCapacity();
        _.bg_spans.clearRetainingCapacity();
    }

    /// Appends a background span, coalescing with the previous span if adjacent & identical color.
    fn pushBgSpan(*_, start_col: u64, end_col: u64, color: TermColor): void ! RaiiColError {
        if (end_col <= start_col) return;
        if (_.bg_spans.len > 0) {
            let last_idx = _.bg_spans.len - 1;
            let s = _.bg_spans.asMutSlice();
            if (s[last_idx].end_col == start_col && s[last_idx].color.eql(color)) {
                s[last_idx].end_col = end_col;
                return;
            }
        }
        _.bg_spans.push(TerminalBgSpan{ start_col: start_col, end_col: end_col, color: color })?;
    }

    fn pushRun(*_, start_col: u64, end_col: u64, pinned: bool, style: TermCellStyle, text: []const u8): void ! RaiiColError {
        let run = TerminalCellRun.init(_.alloc, start_col, end_col, pinned, style);
        run.text.appendSlice(text)?;
        _.runs.push(move run)?;
    }

    fn deinit(*_) {
        _.clearRuns();
        _.bg_spans.deinit();
        _.runs.deinit();
    }

    ~init() { _.deinit(); }
}

// --- Cursor, Scroll, Selection, Search, Hover, IME, Prompts, & Overlays ---

pub enum CursorShape: u8 {
    Block = 0,
    Underline = 1,
    Bar = 2,
}

pub enum CursorVisibility: u8 {
    Visible = 0,
    Hidden = 1,
    ScrolledAway = 2,
}

pub struct CursorSnapshot {
    visibility: CursorVisibility = CursorVisibility.Hidden,
    row: u64 = 0,
    col: u64 = 0,
    shape: CursorShape = CursorShape.Block,
    blink: bool = false,

    static fn visible(row: u64, col: u64, shape: CursorShape, blink: bool): CursorSnapshot {
        return CursorSnapshot{
            visibility: CursorVisibility.Visible,
            row: row,
            col: col,
            shape: shape,
            blink: blink,
        };
    }
}

pub struct ScrollInfo {
    scrollback_len: u64 = 0,
    viewport_offset: u64 = 0,
    viewport_rows: u64 = 0,
}

pub enum SelectionKind: u8 {
    Char = 0,
    Word = 1,
    Line = 2,
    Block = 3,
}

pub struct SelectionPos {
    abs_row: u64 = 0,
    col: u64 = 0,
}

pub struct SelectionOrdered {
    start: SelectionPos = SelectionPos{},
    end: SelectionPos = SelectionPos{},
}

pub struct TermSelection {
    kind: SelectionKind = SelectionKind.Char,
    anchor: SelectionPos = SelectionPos{},
    focus: SelectionPos = SelectionPos{},

    fn ordered(): SelectionOrdered {
        if (_.anchor.abs_row < _.focus.abs_row
            || (_.anchor.abs_row == _.focus.abs_row && _.anchor.col <= _.focus.col)) {
            return SelectionOrdered{ start: _.anchor, end: _.focus };
        }
        return SelectionOrdered{ start: _.focus, end: _.anchor };
    }
}

pub struct SearchMatch {
    abs_row: u64 = 0,
    start_col: u64 = 0,
    end_col: u64 = 0,
}

pub struct HoverLink {
    row: u64 = 0,
    start_col: u64 = 0,
    end_col: u64 = 0,
    target: []const u8 = &.{},
}

pub struct ImePreedit {
    active: bool = false,
    text: []const u8 = &.{},
    cursor_byte: usize = 0,
}

pub enum PromptStatus: u8 {
    Pending = 0,
    Succeeded = 1,
    Failed = 2,
}

pub struct PromptEntry {
    abs_row: u64 = 0,
    status: PromptStatus = PromptStatus.Pending,
}

pub enum ScrollbarVisualState: u8 {
    Hidden = 0,
    Fading = 1,
    Hovered = 2,
    Dragging = 3,
}

pub enum OverlayHoverTarget: u8 {
    None = 0,
    FindCase = 1,
    FindPrev = 2,
    FindNext = 3,
    FindClose = 4,
    PasteCancel = 5,
    PasteConfirm = 6,
}

pub struct FindBarState {
    query: []const u8 = &.{},
    matches: []const SearchMatch = &.{},
    active: usize = 0,
    case_sensitive: bool = false,
    all_selected: bool = false,
}

pub struct SafePastePrompt {
    text: []const u8 = &.{},
    line_count: u64 = 0,
    has_control: bool = false,
    has_bracket_end: bool = false,
}

pub enum TermOverlayKind: u8 {
    None = 0,
    Find = 1,
    SafePaste = 2,
}

pub enum BidiDirection: u8 {
    Auto = 0,
    Ltr = 1,
    Rtl = 2,
}

/// Complete self-contained render snapshot consumed by Track 3-5 GPU renderer.
pub struct TerminalRenderGrid {
    alloc: std.mem.Allocator,
    cols: u64 = 0,
    rows: ManagedVec<TerminalRenderRow>,
    primary_screen: bool = true,
    cursor: CursorSnapshot = CursorSnapshot{},
    scroll: ScrollInfo = ScrollInfo{},
    palette: TermPalette = TermPalette.darkDefault(),
    theme: TermTheme = TermTheme.dark(),
    metrics: CellMetrics = CellMetrics{},
    font_size_pt: f32 = RN_SAFE_FONT_PT,
    mono_face: u8 = FACE_MONO,
    bold_face: u8 = FACE_BOLD,
    italic_face: u8 = FACE_REGULAR,
    bold_italic_face: u8 = FACE_SEMIBOLD,
    focused: bool = true,
    cursor_blink_enabled: bool = true,
    cursor_blink_on: bool = true,
    reverse_video: bool = false,
    password_input: bool = false,
    color_emoji_icons: bool = true,
    bidi_enabled: bool = true,
    bidi_implicit: bool = true,
    bidi_direction: BidiDirection = BidiDirection.Auto,
    width_method: WidthMethod = WidthMethod.Unicode,
    min_contrast: f32 = 1.0,
    bg_alpha: f32 = 1.0,
    dim_alpha: f32 = 0.0,
    view_width_pt: f32 = 0.0,
    view_height_pt: f32 = 0.0,
    top_continued: bool = false,
    title: []const u8 = &.{},
    selection: TermSelection? = null,
    selection_bg_override: TermRgb? = null,
    selection_fg_override: TermRgb? = null,
    hover: HoverLink? = null,
    ime: ImePreedit = ImePreedit{},
    prompts: []const PromptEntry = &.{},
    scrollbar_state: ScrollbarVisualState = ScrollbarVisualState.Hidden,
    scrollbar_fade_alpha: f32 = 0.0,
    overlay_kind: TermOverlayKind = TermOverlayKind.None,
    find_bar: FindBarState = FindBarState{},
    safe_paste: SafePastePrompt = SafePastePrompt{},
    overlay_hover: OverlayHoverTarget = OverlayHoverTarget.None,

    static fn init(alloc: std.mem.Allocator, rows_count: u64, cols: u64): TerminalRenderGrid ! RaiiColError {
        let grid = TerminalRenderGrid{
            alloc: alloc,
            cols: cols,
            rows: ManagedVec<TerminalRenderRow>.init(alloc),
            scroll: ScrollInfo{ scrollback_len: 0, viewport_offset: 0, viewport_rows: rows_count },
        };
        grid.rows.reserve(rows_count as usize)?;
        let r: u64 = 0;
        while (r < rows_count) : (r += 1) { grid.rows.push(TerminalRenderRow.init(alloc))?; }
        return grid;
    }

    /// Populates row `row_idx` from a dense slice of `TerminalRenderCell`s, automatically
    /// coalescing contiguous non-default background spans and style-matched text runs.
    fn populateRowFromCells(*_, row_idx: usize, cells: []const TerminalRenderCell): void ! RaiiColError {
        if (row_idx >= _.rows.len) return;
        let row = &_.rows.asMutSlice()[row_idx];
        row.clearRuns();
        const n = if ((cells.len as u64) > _.cols) (_.cols as usize) else cells.len;
        let c: usize = 0;
        while (c < n) : (c += 1) {
            const cell = cells[c];
            if (!cell.style.bg.isDefault()) row.pushBgSpan(c as u64, (c + 1) as u64, cell.style.bg)?;
        }

        // Coalesce contiguous text runs by `(style, pinned)`.
        c = 0;
        while (c < n) {
            const first = cells[c];
            if (first.is_wide_tail) {
                c += 1;
                continue;
            }
            const first_pinned = first.cp >= 0x80 || first.width > 1;
            const run_start: u64 = c as u64;
            let buf = OwnedBytes.init(_.alloc);
            let cur_col: usize = c;
            while (cur_col < n) {
                const cell = cells[cur_col];
                if (cell.is_wide_tail) {
                    cur_col += 1;
                    continue;
                }
                const cell_pinned = cell.cp >= 0x80 || cell.width > 1;
                if (cell_pinned != first_pinned || !cell.style.eql(first.style)) break;
                let enc: [4]u8 = [0; 4];
                const elen = encodeUtf8(cell.cp, enc[0..]) catch 0;
                if (elen > 0) buf.appendSlice(enc[0..elen])?;
                const step: usize = if (cell.width > 1) (cell.width as usize) else 1;
                cur_col += step;
            }
            if (buf.len > 0) row.pushRun(run_start, cur_col as u64, first_pinned, first.style, buf.asSlice())?;
            c = if (cur_col > c) cur_col else (c + 1);
        }
    }

    fn rowCount(): u64 { return _.rows.len as u64; }

    fn deinit(*_) {
        let rs = _.rows.asMutSlice();
        let i: usize = 0;
        while (i < rs.len) : (i += 1) { rs[i].deinit(); }
        _.rows.deinit();
    }

    ~init() { _.deinit(); }
}

// --- Run Color, Contrast, Underline Ratio & Selection/Search Math ---

@inline
pub fn rnSafePos(v: f32, fallback: f32): f32 { return if (isFiniteF32(v) && v > 0.0) v else fallback; }

@inline
pub fn rnSafeNonneg(v: f32): f32 { return if (isFiniteF32(v) && v > 0.0) v else 0.0; }

@inline
pub fn rnSafeAscent(ch: f32, raw_ascent: f32): f32 {
    return if (isFiniteF32(raw_ascent) && raw_ascent > 0.0) raw_ascent else (ch * 0.78);
}

@inline
pub fn rnSafeScale(raw_scale: f32): f32 {
    return if (isFiniteF32(raw_scale) && raw_scale > 0.0) raw_scale else 1.0;
}

pub fn rnClampAlpha(v: f32, hi: f32, fallback: f32): f32 {
    if (!isFiniteF32(v)) return fallback;
    if (v < 0.0) return 0.0;
    if (v > hi) return hi;
    return v;
}

/// Normalized vertical center of underlines inside a row box of height `ch`.
pub fn rnUnderlineRatio(ch: f32, raw_ascent: f32, raw_descent: f32): f32 {
    const ascent = if (isFiniteF32(raw_ascent) && raw_ascent > 0.0) raw_ascent else (ch * 0.78);
    const descent = if (isFiniteF32(raw_descent) && raw_descent >= 0.0) raw_descent else (ch * 0.22);
    const stroke_t = cellArtLightThickness(ch);
    const text_baseline = (ch + ascent - descent) * 0.5;
    const drop = if (stroke_t * 2.0 > 2.0) (stroke_t * 2.0) else 2.0;
    const raw = (text_baseline + drop) / ch;
    if (raw < 0.5) return 0.5;
    if (raw > 0.95) return 0.95;
    return raw;
}

pub fn rnResolveColor(palette: &TermPalette, color: TermColor, fallback: TermRgb): TermRgb {
    switch (color.kind) {
        .Default => return fallback,
        .Indexed => return palette.getIndexed(color.index),
        .Rgb => return color.rgb,
    }
}

pub struct ResolvedRunColors {
    fg: TermRgb = TermRgb{},
    bg: TermRgb = TermRgb{},
}

pub fn rnResolveRunColors(
    palette: &TermPalette, min_contrast: f32, style: TermCellStyle, base_fg: TermRgb, base_bg: TermRgb
): ResolvedRunColors {
    const fg0 = rnResolveColor(palette, style.fg, base_fg);
    const bg0 = rnResolveColor(palette, style.bg, base_bg);
    const is_rev = style.hasAttr(ATTR_REVERSE);
    const fg1 = if (is_rev) bg0 else fg0;
    const bg1 = if (is_rev) fg0 else bg0;
    const fg2 = if (style.hasAttr(ATTR_DIM)) srgbDimToward(fg1, bg1) else fg1;
    const fg3 = if (min_contrast > 1.0) ensureMinContrast(fg2, bg1, min_contrast) else fg2;
    return ResolvedRunColors{ fg: fg3, bg: bg1 };
}

pub fn rnBestInk(bg: TermRgb): TermRgb {
    const dark = TermRgb.init(17, 19, 24);
    const light = TermRgb.init(245, 246, 250);
    return if (srgbContrastRatio(dark, bg) >= srgbContrastRatio(light, bg)) dark else light;
}

pub struct MatchInk {
    start: u64 = 0,
    end: u64 = 0,
    ink: TermRgb = TermRgb{},
}

pub struct ColSpan {
    c0: u64 = 0,
    c1: u64 = 0,
}

pub fn rnViewportAbsRow(scroll: ScrollInfo, row: u64): u64 {
    const sb = scroll.scrollback_len;
    const off = scroll.viewport_offset;
    const top: u64 = if (off >= sb) 0 else (sb - off);
    return top + row;
}

pub fn rnMatchEndsBefore(m: SearchMatch, abs_row: u64, cols: u64): bool {
    if (cols == 0 || m.end_col <= m.start_col) return true;
    if (m.abs_row >= abs_row) return false;
    const row_off = abs_row - m.abs_row;
    if (row_off >= m.end_col) return true;
    return row_off * cols >= m.end_col;
}

pub fn rnMatchRowSpan(m: SearchMatch, abs_row: u64, cols: u64): ColSpan? {
    if (cols == 0 || m.end_col <= m.start_col || m.abs_row > abs_row) return null;
    const row_off = abs_row - m.abs_row;
    if (row_off >= m.end_col) return null;
    const row_start = row_off * cols;
    if (row_start >= m.end_col) return null;
    const row_end = row_start + cols;
    const lo = if (m.start_col > row_start) m.start_col else row_start;
    const hi = if (m.end_col < row_end) m.end_col else row_end;
    if (lo < hi) return ColSpan{ c0: lo - row_start, c1: hi - row_start };
    return null;
}

pub fn rnActiveInk(grid: &TerminalRenderGrid, abs_row: u64, cols: u64): MatchInk? {
    if (grid.overlay_kind == TermOverlayKind.Find && grid.find_bar.active < grid.find_bar.matches.len) {
        if (sp := rnMatchRowSpan(grid.find_bar.matches[grid.find_bar.active], abs_row, cols)) {
            return MatchInk{ start: sp.c0, end: sp.c1, ink: rnBestInk(grid.theme.active_match_bg) };
        }
    }
    return null;
}

pub fn rnEffectiveCellInk(
    col: u64, step: u64, fg: TermRgb, block_cursor_col: u64?, cursor_text: TermRgb, sel_span: ColSpan?,
    sel_fg_override: TermRgb?, active: MatchInk?
): TermRgb {
    if (cc := block_cursor_col) if (cc >= col && cc < col + step) return cursor_text;
    if (hit := active) if (col < hit.end && col + step > hit.start) return hit.ink;
    if (sfg := sel_fg_override) {
        if (sp := sel_span) if (col < sp.c1 && col + step > sp.c0) return sfg;
    }
    return fg;
}

pub fn rnAllSpaces(text: []const u8): bool {
    let i: usize = 0;
    while (i < text.len) : (i += 1) { if (text[i] != 32) return false; }
    return true;
}

// --- Selection Span, Word Expansion & Wide-Glyph Alignment ---

struct RnCellInfo {
    cls: u8 = 3,
    kind: u8 = 0,
}

fn rnScalarWordClass(cp: u32): u8 {
    if (cp == 0) return 3;
    if (cp <= 32) return 0;
    const is_word = (cp >= 48 && cp <= 57)
        || (cp >= 65 && cp <= 90)
        || (cp >= 97 && cp <= 122)
        || cp == 95
        || cp >= 128;
    return if (is_word) 1 else 2;
}

pub fn rnClusterWidth(text: []const u8, at: usize, next: usize, method: WidthMethod): u64 {
    const w = strWidthRangeWith(text, at, next, method, 0);
    return if (w == 0) 1 else w;
}

fn rnBuildRowCells(
    alloc: std.mem.Allocator, row: &TerminalRenderRow, cols: u64, method: WidthMethod
): ManagedVec<RnCellInfo> ! RaiiColError {
    let cells = ManagedVec<RnCellInfo>.init(alloc);
    cells.reserve(cols as usize)?;
    let ci: u64 = 0;
    while (ci < cols) : (ci += 1) {
        cells.push(RnCellInfo{ cls: 3, kind: 0 })?;
    }
    let cmut = cells.asMutSlice();
    const runs = row.runs.asSlice();
    let ri: usize = 0;
    while (ri < runs.len) : (ri += 1) {
        const run = &runs[ri];
        if (run.end_col <= run.start_col) continue;
        const r_end = if (run.end_col > cols) cols else run.end_col;
        const text = run.textSlice();
        let cur_col = run.start_col;
        if (!run.pinned) {
            let at: usize = 0;
            while (at < text.len && cur_col < r_end) : (at += 1) {
                cmut[cur_col as usize] = RnCellInfo{ cls: rnScalarWordClass(text[at] as u32), kind: 0 };
                cur_col += 1;
            }
        } else {
            let at: usize = 0;
            while (at < text.len && cur_col < r_end) {
                const next = clusterEndBounded(text, at, text.len);
                const step_d = decodeUtf8Lossy(text, at);
                const cls = rnScalarWordClass(step_d.codepoint);
                const span_w = rnClusterWidth(text, at, next, method);
                const c_end = if (cur_col + span_w > r_end) r_end else (cur_col + span_w);
                if (c_end >= cur_col + 2) {
                    cmut[cur_col as usize] = RnCellInfo{ cls: cls, kind: 1 };
                    let tc = cur_col + 1;
                    while (tc < c_end) : (tc += 1) {
                        cmut[tc as usize] = RnCellInfo{ cls: cls, kind: 2 };
                    }
                    cur_col = c_end;
                } else {
                    cmut[cur_col as usize] = RnCellInfo{ cls: cls, kind: 0 };
                    cur_col += 1;
                }
                at = if (next > at) next else (at + 1);
            }
        }
    }
    return cells;
}

fn rnAlignWideSpan(cells: []const RnCellInfo, cols: u64, c0_in: u64, c1_in: u64): ColSpan {
    let c0 = c0_in;
    let c1 = c1_in;
    if (c0 < cols && cells[c0 as usize].kind == 2 && c0 > 0) c0 -= 1;
    if (c1 > c0 && c1 < cols && cells[(c1 - 1) as usize].kind == 1) c1 += 1;
    return ColSpan{ c0: c0, c1: c1 };
}

fn rnExpandWordCells(cells: []const RnCellInfo, col: u64, cols: u64): ColSpan {
    if (cols == 0) return ColSpan{ c0: 0, c1: 0 };
    const clamped = if (col >= cols) (cols - 1) else col;
    const want = cells[clamped as usize].cls;
    let lo = clamped;
    while (lo > 0 && cells[(lo - 1) as usize].cls == want) { lo -= 1; }
    let hi = clamped + 1;
    while (hi < cols && cells[hi as usize].cls == want) { hi += 1; }
    return ColSpan{ c0: lo, c1: hi };
}

pub fn rnLineSelBounds(grid: &TerminalRenderGrid, start_abs: u64, end_abs: u64): ColSpan {
    const rows = grid.rowCount();
    if (rows == 0) return ColSpan{ c0: start_abs, c1: end_abs };
    const top_abs = rnViewportAbsRow(grid.scroll, 0);
    const bot_abs = top_abs + rows;
    const rslice = grid.rows.asSlice();
    let sr = start_abs;
    let er = end_abs;
    if (sr > top_abs && sr < bot_abs) {
        while (sr > top_abs && rslice[(sr - 1 - top_abs) as usize].wrapped) { sr -= 1; }
    }
    if (er >= top_abs && er < bot_abs) {
        while (er + 1 < bot_abs && rslice[(er - top_abs) as usize].wrapped) { er += 1; }
    } else if (grid.top_continued && er + 1 == top_abs) {
        er = top_abs;
        while (er + 1 < bot_abs && rslice[(er - top_abs) as usize].wrapped) { er += 1; }
    }
    return ColSpan{ c0: sr, c1: er };
}

pub fn rnSelectionSpan(
    alloc: std.mem.Allocator, grid: &TerminalRenderGrid, sel: TermSelection, row_idx: u64, abs_row: u64,
    cols: u64, line_sr: u64, line_er: u64
): (ColSpan?) ! RaiiColError {
    if (cols == 0 || row_idx >= grid.rowCount()) return null;
    const ord = sel.ordered();
    if (sel.kind == SelectionKind.Line) {
        if (abs_row >= line_sr && abs_row <= line_er) return ColSpan{ c0: 0, c1: cols };
        return null;
    }
    if (abs_row < ord.start.abs_row || abs_row > ord.end.abs_row) return null;
    if (sel.kind == SelectionKind.Word && abs_row > ord.start.abs_row && abs_row < ord.end.abs_row) {
        return ColSpan{ c0: 0, c1: cols };
    }
    const cells = rnBuildRowCells(alloc, &grid.rows.asSlice()[row_idx as usize], cols, grid.width_method)?;
    const cv = cells.asSlice();
    switch (sel.kind) {
        .Line => return ColSpan{ c0: 0, c1: cols },
        .Block => {
            const lo = if (sel.anchor.col <= sel.focus.col) sel.anchor.col else sel.focus.col;
            const hi_inc = if (sel.anchor.col <= sel.focus.col) sel.focus.col else sel.anchor.col;
            const hi_raw = if (hi_inc >= cols) cols else (hi_inc + 1);
            const sp = rnAlignWideSpan(cv, cols, lo, hi_raw);
            return if (sp.c0 < sp.c1) sp else null;
        },
        .Char => {
            const c0_raw = if (abs_row == ord.start.abs_row)
                (if (ord.start.col >= cols) cols else ord.start.col)
            else
                0;
            const c1_raw = if (abs_row == ord.end.abs_row)
                (if (ord.end.col >= cols) cols else (ord.end.col + 1))
            else
                cols;
            const sp = rnAlignWideSpan(cv, cols, c0_raw, c1_raw);
            return if (sp.c0 < sp.c1) sp else null;
        },
        .Word => {
            const c0_raw = if (abs_row == ord.start.abs_row) rnExpandWordCells(cv, ord.start.col, cols).c0 else 0;
            const c1_raw = if (abs_row == ord.end.abs_row) rnExpandWordCells(cv, ord.end.col, cols).c1 else cols;
            const clamped_c1 = if (c1_raw > cols) cols else c1_raw;
            const sp = rnAlignWideSpan(cv, cols, c0_raw, clamped_c1);
            return if (sp.c0 < sp.c1) sp else null;
        },
    }
}

// --- UCD 16.0.0 Color Emoji Classification Tables (1:1 Port of render.blood) ---

const EMOJI_PRES_RANGES: [160]u32 = [
    0x231A, 0x231B, 0x23E9, 0x23EC, 0x23F0, 0x23F0, 0x23F3, 0x23F3,
    0x25FD, 0x25FE, 0x2614, 0x2615, 0x2648, 0x2653, 0x267F, 0x267F,
    0x2693, 0x2693, 0x26A1, 0x26A1, 0x26AA, 0x26AB, 0x26BD, 0x26BE,
    0x26C4, 0x26C5, 0x26CE, 0x26CE, 0x26D4, 0x26D4, 0x26EA, 0x26EA,
    0x26F2, 0x26F3, 0x26F5, 0x26F5, 0x26FA, 0x26FA, 0x26FD, 0x26FD,
    0x2705, 0x2705, 0x270A, 0x270B, 0x2728, 0x2728, 0x274C, 0x274C,
    0x274E, 0x274E, 0x2753, 0x2755, 0x2757, 0x2757, 0x2795, 0x2797,
    0x27B0, 0x27B0, 0x27BF, 0x27BF, 0x2B1B, 0x2B1C, 0x2B50, 0x2B50,
    0x2B55, 0x2B55, 0x1F004, 0x1F004, 0x1F0CF, 0x1F0CF, 0x1F18E, 0x1F18E,
    0x1F191, 0x1F19A, 0x1F1E6, 0x1F1FF, 0x1F201, 0x1F201, 0x1F21A, 0x1F21A,
    0x1F22F, 0x1F22F, 0x1F232, 0x1F236, 0x1F238, 0x1F23A, 0x1F250, 0x1F251,
    0x1F300, 0x1F320, 0x1F32D, 0x1F335, 0x1F337, 0x1F37C, 0x1F37E, 0x1F393,
    0x1F3A0, 0x1F3CA, 0x1F3CF, 0x1F3D3, 0x1F3E0, 0x1F3F0, 0x1F3F4, 0x1F3F4,
    0x1F3F8, 0x1F43E, 0x1F440, 0x1F440, 0x1F442, 0x1F4FC, 0x1F4FF, 0x1F53D,
    0x1F54B, 0x1F54E, 0x1F550, 0x1F567, 0x1F57A, 0x1F57A, 0x1F595, 0x1F596,
    0x1F5A4, 0x1F5A4, 0x1F5FB, 0x1F64F, 0x1F680, 0x1F6C5, 0x1F6CC, 0x1F6CC,
    0x1F6D0, 0x1F6D2, 0x1F6D5, 0x1F6D7, 0x1F6DC, 0x1F6DF, 0x1F6EB, 0x1F6EC,
    0x1F6F4, 0x1F6FC, 0x1F7E0, 0x1F7EB, 0x1F7F0, 0x1F7F0, 0x1F90C, 0x1F93A,
    0x1F93C, 0x1F945, 0x1F947, 0x1F9FF, 0x1FA70, 0x1FA7C, 0x1FA80, 0x1FA89,
    0x1FA8F, 0x1FAC6, 0x1FACE, 0x1FADC, 0x1FADF, 0x1FAE9, 0x1FAF0, 0x1FAF8,
];

const EMOJI_TEXT_RANGES: [238]u32 = [
    0x23, 0x23, 0x2A, 0x2A, 0x30, 0x39, 0xA9, 0xA9,
    0xAE, 0xAE, 0x203C, 0x203C, 0x2049, 0x2049, 0x2122, 0x2122,
    0x2139, 0x2139, 0x2194, 0x2199, 0x21A9, 0x21AA, 0x2328, 0x2328,
    0x23CF, 0x23CF, 0x23ED, 0x23EF, 0x23F1, 0x23F2, 0x23F8, 0x23FA,
    0x24C2, 0x24C2, 0x25AA, 0x25AB, 0x25B6, 0x25B6, 0x25C0, 0x25C0,
    0x25FB, 0x25FC, 0x2600, 0x2604, 0x260E, 0x260E, 0x2611, 0x2611,
    0x2618, 0x2618, 0x261D, 0x261D, 0x2620, 0x2620, 0x2622, 0x2623,
    0x2626, 0x2626, 0x262A, 0x262A, 0x262E, 0x262F, 0x2638, 0x263A,
    0x2640, 0x2640, 0x2642, 0x2642, 0x265F, 0x2660, 0x2663, 0x2663,
    0x2665, 0x2666, 0x2668, 0x2668, 0x267B, 0x267B, 0x267E, 0x267E,
    0x2692, 0x2692, 0x2694, 0x2697, 0x2699, 0x2699, 0x269B, 0x269C,
    0x26A0, 0x26A0, 0x26A7, 0x26A7, 0x26B0, 0x26B1, 0x26C8, 0x26C8,
    0x26CF, 0x26CF, 0x26D1, 0x26D1, 0x26D3, 0x26D3, 0x26E9, 0x26E9,
    0x26F0, 0x26F1, 0x26F4, 0x26F4, 0x26F7, 0x26F9, 0x2702, 0x2702,
    0x2708, 0x2709, 0x270C, 0x270D, 0x270F, 0x270F, 0x2712, 0x2712,
    0x2714, 0x2714, 0x2716, 0x2716, 0x271D, 0x271D, 0x2721, 0x2721,
    0x2733, 0x2734, 0x2744, 0x2744, 0x2747, 0x2747, 0x2763, 0x2764,
    0x27A1, 0x27A1, 0x2934, 0x2935, 0x2B05, 0x2B07, 0x3030, 0x3030,
    0x303D, 0x303D, 0x3297, 0x3297, 0x3299, 0x3299, 0x1F170, 0x1F171,
    0x1F17E, 0x1F17F, 0x1F202, 0x1F202, 0x1F237, 0x1F237, 0x1F321, 0x1F321,
    0x1F324, 0x1F32C, 0x1F336, 0x1F336, 0x1F37D, 0x1F37D, 0x1F396, 0x1F397,
    0x1F399, 0x1F39B, 0x1F39E, 0x1F39F, 0x1F3CB, 0x1F3CE, 0x1F3D4, 0x1F3DF,
    0x1F3F3, 0x1F3F3, 0x1F3F5, 0x1F3F5, 0x1F3F7, 0x1F3F7, 0x1F43F, 0x1F43F,
    0x1F441, 0x1F441, 0x1F4FD, 0x1F4FD, 0x1F549, 0x1F54A, 0x1F56F, 0x1F570,
    0x1F573, 0x1F579, 0x1F587, 0x1F587, 0x1F58A, 0x1F58D, 0x1F590, 0x1F590,
    0x1F5A5, 0x1F5A5, 0x1F5A8, 0x1F5A8, 0x1F5B1, 0x1F5B2, 0x1F5BC, 0x1F5BC,
    0x1F5C2, 0x1F5C4, 0x1F5D1, 0x1F5D3, 0x1F5DC, 0x1F5DE, 0x1F5E1, 0x1F5E1,
    0x1F5E3, 0x1F5E3, 0x1F5E8, 0x1F5E8, 0x1F5EF, 0x1F5EF, 0x1F5F3, 0x1F5F3,
    0x1F5FA, 0x1F5FA, 0x1F6CB, 0x1F6CB, 0x1F6CD, 0x1F6CF, 0x1F6E0, 0x1F6E5,
    0x1F6E9, 0x1F6E9, 0x1F6F0, 0x1F6F0, 0x1F6F3, 0x1F6F3,
];

fn inRangePairs(cp: u32, pairs: []const u32): bool {
    let lo: usize = 0;
    let hi: usize = pairs.len / 2;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const idx = mid * 2;
        if (cp < pairs[idx]) {
            hi = mid;
        } else if (cp > pairs[idx + 1]) {
            lo = mid + 1;
        } else { return true; }
    }
    return false;
}

fn isEmojiPresentation(cp: u32): bool {
    if (cp < 0x231A || cp > 0x1FAF8) return false;
    return inRangePairs(cp, EMOJI_PRES_RANGES[0..]);
}

fn isEmojiScalar(cp: u32): bool {
    if (isEmojiPresentation(cp)) return true;
    if (cp < 0x23 || cp > 0x1F6F3) return false;
    return inRangePairs(cp, EMOJI_TEXT_RANGES[0..]);
}

fn isKeycapBase(cp: u32): bool { return cp == 0x23 || cp == 0x2A || (cp >= 0x30 && cp <= 0x39); }

fn isRegionalIndicator(cp: u32): bool { return cp >= 0x1F1E6 && cp <= 0x1F1FF; }

/// True when UTF-8 grapheme cluster `cluster` renders as a color emoji icon.
pub fn rnIsColorEmoji(cluster: []const u8): bool {
    if (cluster.len == 0) return false;
    let at: usize = 0;
    let count: usize = 0;
    let first: u32 = 0;
    let second: u32 = 0;
    let has_vs16 = false;
    let has_zwj = false;
    let has_keycap = false;
    while (at < cluster.len) {
        const step = decodeUtf8Lossy(cluster, at);
        if (step.len == 0) break;
        const cp = step.codepoint;
        if (cp == 0xFE0E) return false;
        if (cp == 0xFE0F) { has_vs16 = true; }
        else if (cp == 0x200D) { has_zwj = true; }
        else if (cp == 0x20E3) { has_keycap = true; }
        if (count == 0) { first = cp; }
        else if (count == 1) { second = cp; }
        count += 1;
        at += step.len as usize;
    }
    if (count == 0) return false;
    if (isKeycapBase(first)) return has_vs16 && has_keycap;
    if (isRegionalIndicator(first)) return count >= 2 && isRegionalIndicator(second);
    if (has_vs16 || has_zwj) return isEmojiScalar(first);
    return isEmojiPresentation(first);
}

// --- UAX #9 BiDi Row Column Map & RTL Bracket Mirroring ---

/// Per-row visual/logical column mapping for BiDi-reordered rows.
pub struct RnBidiRow {
    v2l: ManagedVec<u64>,
    l2v: ManagedVec<u64>,
    rtl: ManagedVec<bool>,

    static fn empty(alloc: std.mem.Allocator): RnBidiRow {
        return RnBidiRow{
            v2l: ManagedVec<u64>.init(alloc),
            l2v: ManagedVec<u64>.init(alloc),
            rtl: ManagedVec<bool>.init(alloc),
        };
    }

    fn isActive(): bool { return _.l2v.len > 0; }

    fn visCol(col: u64): u64 {
        const s = _.l2v.asSlice();
        return if ((col as usize) < s.len) s[col as usize] else col;
    }

    fn isRtlCol(col: u64): bool {
        const s = _.rtl.asSlice();
        return if ((col as usize) < s.len) s[col as usize] else false;
    }

    fn deinit(*_) {
        _.v2l.deinit();
        _.l2v.deinit();
        _.rtl.deinit();
    }

    ~init() { _.deinit(); }
}

pub struct VisualSeg {
    seg_lo: u64 = 0,
    seg_hi: u64 = 0,
    next_c: u64 = 0,
}

/// Consumes the maximal prefix of logical columns `[c0, c1)` whose mapped visual columns form a
/// single contiguous inclusive range `[seg_lo, seg_hi]`.
pub fn rnNextVisualSeg(bm: &RnBidiRow, c0: u64, c1: u64): VisualSeg {
    const vc = bm.visCol(c0);
    let seg_lo = vc;
    let seg_hi = vc;
    let c = c0 + 1;
    while (c < c1) {
        const nvc = bm.visCol(c);
        if (nvc == seg_hi + 1) {
            seg_hi = nvc;
            c += 1;
        } else if (seg_lo > 0 && nvc + 1 == seg_lo) {
            seg_lo = nvc;
            c += 1;
        } else { break; }
    }
    return VisualSeg{ seg_lo: seg_lo, seg_hi: seg_hi, next_c: c };
}

/// Mirrors common paired ASCII/Unicode brackets for RTL columns (UAX #9 L4).
pub fn bidiMirrorBracket(cp: u32): u32 {
    if (cp == '(') return ')';
    if (cp == ')') return '(';
    if (cp == '[') return ']';
    if (cp == ']') return '[';
    if (cp == '{') return '}';
    if (cp == '}') return '{';
    if (cp == '<') return '>';
    if (cp == '>') return '<';
    if (cp == 0x00AB) return 0x00BB;
    if (cp == 0x00BB) return 0x00AB;
    if (cp == 0x2039) return 0x203A;
    if (cp == 0x203A) return 0x2039;
    return cp;
}

/// Computes UAX #9 visual/logical column mapping for `row_idx`, returning `null` (zero allocs)
/// when BiDi is disabled or the row resolves to pure LTR identity.
pub fn rnBidiRowMap(
    alloc: std.mem.Allocator, grid: &TerminalRenderGrid, row_idx: u64, vis_cols: u64
): (RnBidiRow?) ! RaiiColError {
    if (!grid.bidi_enabled || !grid.bidi_implicit || vis_cols == 0 || row_idx >= grid.rowCount()) return null;
    const row = &grid.rows.asSlice()[row_idx as usize];
    const runs = row.runs.asSlice();
    if (grid.bidi_direction != BidiDirection.Rtl) {
        let may_reorder = false;
        let ri: usize = 0;
        while (ri < runs.len) : (ri += 1) {
            const run = &runs[ri];
            if (!run.pinned || run.end_col <= run.start_col || run.start_col >= vis_cols) continue;
            const text = run.textSlice();
            let at: usize = 0;
            while (at < text.len) {
                if (text[at] < 0x80) {
                    at += 1;
                } else {
                    const st = decodeUtf8Lossy(text, at);
                    if (st.len == 0) break;
                    const cp = st.codepoint;
                    if (cp >= RN_BIDI_RTL_MIN_CP && (cp < 0x3000 || cp >= 0xFB1D)) {
                        const cls = bidiClass(cp);
                        if (cls == BIDI_R || cls == BIDI_AL || cls == BIDI_AN) {
                            may_reorder = true;
                            break;
                        }
                    }
                    at += st.len as usize;
                }
            }
            if (may_reorder) break;
        }
        if (!may_reorder) return null;
    }
    const n: usize = vis_cols as usize;
    let levels = ManagedVec<u8>.init(alloc);
    levels.reserve(n)?;
    let v2l = ManagedVec<u64>.init(alloc);
    v2l.reserve(n)?;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        levels.push(bidiPackClass(bidiClass(0x20), true))?;
        v2l.push(i as u64)?;
    }
    let lv_mut = levels.asMutSlice();
    let base_rtl = grid.bidi_direction == BidiDirection.Rtl;
    let first_strong_seen = grid.bidi_direction != BidiDirection.Auto;
    let ri: usize = 0;
    while (ri < runs.len) : (ri += 1) {
        const run = &runs[ri];
        if (run.end_col <= run.start_col || run.start_col >= vis_cols) continue;
        const r_end = if (run.end_col > vis_cols) vis_cols else run.end_col;
        const text = run.textSlice();
        let cur_col = run.start_col;
        let at: usize = 0;
        while (at < text.len && cur_col < r_end) {
            const next = if (run.pinned) clusterEndBounded(text, at, text.len) else (at + 1);
            const st = decodeUtf8Lossy(text, at);
            const cls = bidiClass(st.codepoint);
            if (!first_strong_seen) {
                if (cls == BIDI_R || cls == BIDI_AL) { base_rtl = true; first_strong_seen = true; }
                else if (cls == BIDI_L) { base_rtl = false; first_strong_seen = true; }
            }
            const packed = bidiPackClass(cls, cls == BIDI_WS);
            const span_w = if (run.pinned) rnClusterWidth(text, at, next, grid.width_method) else 1;
            const c_end = if (cur_col + span_w > r_end) r_end else (cur_col + span_w);
            let cc = cur_col;
            while (cc < c_end) : (cc += 1) { lv_mut[cc as usize] = packed; }
            cur_col = c_end;
            at = if (next > at) next else (at + 1);
        }
    }
    bidiResolveImplicitInPlace(lv_mut, base_rtl);
    // Keep a copy of resolved logical levels before L2 reordering mutates `levels`.
    let rtl = ManagedVec<bool>.init(alloc);
    rtl.reserve(n)?;
    let any_change = false;
    i = 0;
    while (i < n) : (i += 1) {
        const is_rtl = (lv_mut[i] & 1) != 0;
        if (is_rtl) any_change = true;
        rtl.push(is_rtl)?;
    }
    bidiReorderByLevels(v2l.asMutSlice(), 0, lv_mut);
    let l2v = ManagedVec<u64>.init(alloc);
    l2v.reserve(n)?;
    i = 0;
    while (i < n) : (i += 1) { l2v.push(0)?; }
    let l2v_mut = l2v.asMutSlice();
    const v2l_s = v2l.asSlice();
    i = 0;
    while (i < n) : (i += 1) {
        const lc = v2l_s[i];
        if (lc != (i as u64)) any_change = true;
        if ((lc as usize) < n) l2v_mut[lc as usize] = i as u64;
    }
    if (!any_change) return null;
    return RnBidiRow{ v2l: move v2l, l2v: move l2v, rtl: move rtl };
}
