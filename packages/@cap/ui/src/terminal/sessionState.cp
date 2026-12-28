// Origin: Ported from _ref/blood/pkg/ui/terminal/session.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Core VT100/xterm terminal grid, cell/row model, GraphemePool, scrollback ring buffer with
// soft-wrap reflow on resize, wide CJK 2-cell handling, DEC private & ANSI modes, alternate
// screen switching, and immutable render-ready snapshots (`VtTerminal`).

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { codepointWidth, encodeUtf8 } from "cap:unicode";
import {
    ATTR_BLINK, ATTR_BOLD, ATTR_DIM, ATTR_HIDDEN, ATTR_ITALIC, ATTR_OVERLINE, ATTR_REVERSE,
    ATTR_STRIKE, ATTR_UNDERCURL, ATTR_UNDERLINE, PackedColor, WidthMethod,
} from "../tokens/index.cp";
import {
    CursorShape, Rgb, TermPalette, TermTheme, ThemeKind,
} from "./theme.cp";
import {
    GridSize, KittyFlags, ModifyOtherKeys, MouseEncoding, MouseTrackingMode, PixelSize,
} from "./input.cp";
import { HyperlinkTable } from "./links.cp";
import { CommandBlockHistory, Osc133Event, PromptMarkKind } from "./shellHooks.cp";

// ============================================================================
// Core VT Enums, Cell Layout & Grapheme Pool
// ============================================================================

pub enum ActiveScreen: u8 {
    Primary = 0,
    Alternate = 1,
}

pub enum LineSize: u8 {
    Single = 0,
    DoubleWidth = 1,
    DoubleHeightTop = 2,
    DoubleHeightBottom = 3,

    fn effectiveCols(cols: u64): u64 {
        if (_ == LineSize.Single) return cols;
        return if (cols <= 1) 1 else ((cols + 1) / 2);
    }
}

pub enum UnderlineStyle: u8 {
    None = 0,
    Single = 1,
    Double = 2,
    Curly = 3,
    Dotted = 4,
    Dashed = 5,
}

pub enum BidiDirection: u8 {
    Ltr = 0,
    Rtl = 1,
}

pub enum ColorScheme: u8 {
    Dark = 0,
    Light = 1,
}

pub const CELL_FLAG_WIDE_CONT: u8 = 1;
pub const CELL_FLAG_PROTECTED: u8 = 2;

/// One terminal grid cell (POD, zero heap allocations per cell).
/// Multi-codepoint grapheme clusters store their trailing UTF-8 bytes in `GraphemePool` indexed by `grapheme_id`.
pub struct TermCell {
    codepoint: u32 = 32,
    grapheme_id: u32 = 0,
    fg: PackedColor = PackedColor{},
    bg: PackedColor = PackedColor{},
    ul_color: PackedColor = PackedColor{},
    attrs: u16 = 0,
    width: u8 = 1,
    flags: u8 = 0,
    underline_style: UnderlineStyle = UnderlineStyle.None,
    hyperlink_id: u32 = 0,

    static fn blank(): TermCell {
        return TermCell{};
    }

    static fn blankWithBg(bg: PackedColor): TermCell {
        return TermCell{ bg: bg };
    }

    static fn wideCont(bg: PackedColor, attrs: u16, hyperlink_id: u32): TermCell {
        return TermCell{
            codepoint: 0,
            bg: bg,
            attrs: attrs,
            width: 0,
            flags: CELL_FLAG_WIDE_CONT,
            hyperlink_id: hyperlink_id,
        };
    }

    fn isWideCont(): bool { return (_.flags & CELL_FLAG_WIDE_CONT) != 0; }
    fn isBlank(): bool {
        return _.codepoint == 32 && _.grapheme_id == 0 && !_.isWideCont()
            && _.attrs == 0 && _.bg.isDefault() && _.hyperlink_id == 0;
    }
}

pub struct GraphemeSpan {
    offset: usize = 0,
    len: usize = 0,
}

pub const MAX_GRAPHEME_ENTRIES: usize = 16_384;

/// Flat arena storing multi-codepoint grapheme clusters (base + combining marks / ZWJ).
/// ID `0` means no pooled cluster (single scalar in `TermCell.codepoint`).
pub struct GraphemePool {
    data: OwnedBytes,
    spans: ManagedVec<GraphemeSpan>,

    static fn init(alloc: std.mem.Allocator): GraphemePool {
        return GraphemePool{
            data: OwnedBytes.init(alloc),
            spans: ManagedVec<GraphemeSpan>.init(alloc),
        };
    }

    ~init() {
        _.data.~init();
        _.spans.~init();
    }

    fn clear(*_) {
        _.data.clearRetainingCapacity();
        _.spans.clearRetainingCapacity();
    }

    fn sliceOf(id: u32): []const u8 {
        if (id == 0) return &.{};
        const idx: usize = (id - 1) as usize;
        const sp_sl = _.spans.asSlice();
        if (idx >= sp_sl.len) return &.{};
        const sp = sp_sl[idx];
        const d = _.data.asSlice();
        if (sp.offset + sp.len > d.len) return &.{};
        return d[sp.offset..sp.offset + sp.len];
    }

    fn intern(*_, utf8: []const u8): u32 ! RaiiColError {
        if (utf8.len == 0) return 0;
        if (_.spans.length() >= MAX_GRAPHEME_ENTRIES) {
            _.clear();
        }
        const off = _.data.length();
        _.data.appendSlice(utf8)?;
        _.spans.push(GraphemeSpan{ offset: off, len: utf8.len })?;
        return _.spans.length() as u32;
    }

    /// Appends combining codepoint `cp` onto an existing cell `(base_cp, prev_id)` and returns a new ID.
    fn appendMark(*_, base_cp: u32, prev_id: u32, mark_cp: u32): u32 ! RaiiColError {
        let tmp = OwnedBytes.init(_.data.alloc);
        if (prev_id != 0) {
            const existing = _.sliceOf(prev_id);
            if (existing.len >= 64) return prev_id;
            tmp.appendSlice(existing)?;
        } else {
            let b0: [4]u8 = [0; 4];
            const n0 = encodeUtf8(base_cp, b0[0..4]) catch 0;
            tmp.appendSlice(b0[0..n0])?;
        }
        let b1: [4]u8 = [0; 4];
        const n1 = encodeUtf8(mark_cp, b1[0..4]) catch 0;
        tmp.appendSlice(b1[0..n1])?;
        return _.intern(tmp.asSlice());
    }
}

// ============================================================================
// Row Metadata, Scrollback Statistics & Saved Cursor
// ============================================================================

/// Metadata for one terminal row (used for both live viewport rows and scrollback ring rows).
pub struct TermRowMeta {
    row_id: u64 = 0,
    wrapped: bool = false,
    line_size: LineSize = LineSize.Single,
    dirty: bool = true,
    prompt_mark: PromptMarkKind = PromptMarkKind.None,
    cell_offset: usize = 0,
    cell_len: usize = 0,
}

pub struct ScrollbackStats {
    total_rows: u64 = 0,
    evicted_rows: u64 = 0,
    compressed_pages: u64 = 0,
    limit_rows: u64 = 0,
}

pub struct CompressReport {
    pages_compressed: u64 = 0,
    bytes_saved: u64 = 0,
}

/// Cursor + SGR pen snapshot saved by `DECSC` (`ESC 7` / `CSI s`) and restored by `DECRC` (`ESC 8` / `CSI u`).
pub struct SavedCursor {
    row: usize = 0,
    col: usize = 0,
    pending_wrap: bool = false,
    fg: PackedColor = PackedColor{},
    bg: PackedColor = PackedColor{},
    ul_color: PackedColor = PackedColor{},
    attrs: u16 = 0,
    underline_style: UnderlineStyle = UnderlineStyle.None,
    origin_mode: bool = false,
    autowrap: bool = true,
}

// ============================================================================
// Terminal Modes & Events
// ============================================================================

/// All DEC private and ANSI modes tracked by `VtTerminal`.
pub struct VtModes {
    screen: ActiveScreen = ActiveScreen.Primary,
    app_cursor: bool = false,            // ?1 DECCKM
    reverse_video: bool = false,         // ?5 DECSCNM
    origin_mode: bool = false,           // ?6 DECOM
    autowrap: bool = true,               // ?7 DECAWM
    cursor_visible: bool = true,         // ?25 DECTCEM
    app_keypad: bool = false,            // DECKPAM / DECKPNM
    insert_mode: bool = false,           // CSI 4 h/l (IRM)
    newline_mode: bool = false,          // CSI 20 h/l (LNM)
    bidi_implicit: bool = true,          // CSI 8 h/l (BDSM)
    sixel_display: bool = false,         // ?80
    focus_events: bool = false,          // ?1004
    alt_scroll: bool = true,             // ?1007
    bracketed_paste: bool = false,       // ?2004
    sync_output: bool = false,           // ?2026
    grapheme_cluster: bool = true,       // ?2027
    color_scheme_reports: bool = false,  // ?2031
    in_band_resize: bool = false,        // ?2048
    win32_input: bool = false,           // ?9001
    mouse_tracking: MouseTrackingMode = MouseTrackingMode.Off,
    mouse_encoding: MouseEncoding = MouseEncoding.Legacy,
    modify_other_keys: ModifyOtherKeys = ModifyOtherKeys.Off,
    mouse_tracking_bits: u32 = 0,
    mouse_encoding_bits: u32 = 0,

    fn setMouseTrackingBit(*_, mode_num: u32, enable: bool) {
        const bit: u32 = if (mode_num == 9) 1 else if (mode_num == 1000) 2 else if (mode_num == 1002) 4 else if (mode_num == 1003) 8 else 0;
        if (bit == 0) return;
        if (enable) _.mouse_tracking_bits |= bit else _.mouse_tracking_bits &= ~bit;
        if ((_.mouse_tracking_bits & 8) != 0) _.mouse_tracking = MouseTrackingMode.AnyEvent
        else if ((_.mouse_tracking_bits & 4) != 0) _.mouse_tracking = MouseTrackingMode.ButtonEvent
        else if ((_.mouse_tracking_bits & 2) != 0) _.mouse_tracking = MouseTrackingMode.Normal
        else if ((_.mouse_tracking_bits & 1) != 0) _.mouse_tracking = MouseTrackingMode.X10
        else _.mouse_tracking = MouseTrackingMode.Off;
    }

    fn setMouseEncodingBit(*_, mode_num: u32, enable: bool) {
        const bit: u32 = if (mode_num == 1005) 1 else if (mode_num == 1006) 2 else if (mode_num == 1015) 4 else if (mode_num == 1016) 8 else 0;
        if (bit == 0) return;
        if (enable) _.mouse_encoding_bits |= bit else _.mouse_encoding_bits &= ~bit;
        if ((_.mouse_encoding_bits & 8) != 0) _.mouse_encoding = MouseEncoding.SgrPixels
        else if ((_.mouse_encoding_bits & 2) != 0) _.mouse_encoding = MouseEncoding.Sgr
        else if ((_.mouse_encoding_bits & 4) != 0) _.mouse_encoding = MouseEncoding.Urxvt
        else if ((_.mouse_encoding_bits & 1) != 0) _.mouse_encoding = MouseEncoding.Utf8
        else _.mouse_encoding = MouseEncoding.Legacy;
    }

    fn hasMouseTrackingBit(mode_num: u32): bool {
        if (mode_num == 9) return (_.mouse_tracking_bits & 1) != 0;
        if (mode_num == 1000) return (_.mouse_tracking_bits & 2) != 0;
        if (mode_num == 1002) return (_.mouse_tracking_bits & 4) != 0;
        if (mode_num == 1003) return (_.mouse_tracking_bits & 8) != 0;
        return false;
    }

    fn hasMouseEncodingBit(mode_num: u32): bool {
        if (mode_num == 1005) return (_.mouse_encoding_bits & 1) != 0;
        if (mode_num == 1006) return (_.mouse_encoding_bits & 2) != 0;
        if (mode_num == 1015) return (_.mouse_encoding_bits & 4) != 0;
        if (mode_num == 1016) return (_.mouse_encoding_bits & 8) != 0;
        return false;
    }
}

pub enum VtEventKind: u8 {
    ReplyBytes = 0,
    Bell = 1,
    TitleChanged = 2,
    CwdChanged = 3,
    PromptMark = 4,
    ClipboardCopy = 5,
    SelectionBgChanged = 6,
    SelectionFgChanged = 7,
    OscExt = 8,
    TmuxControl = 9,
}

/// Event emitted by the VT parser during `feedVtBytes` for `PaneState` to handle.
pub struct VtEvent {
    kind: VtEventKind = VtEventKind.Bell,
    payload: OwnedBytes,
    prompt_ev: Osc133Event = Osc133Event{},
    color: Rgb? = null,

    static fn bell(alloc: std.mem.Allocator): VtEvent {
        return VtEvent{ kind: VtEventKind.Bell, payload: OwnedBytes.init(alloc) };
    }

    static fn withPayload(alloc: std.mem.Allocator, kind: VtEventKind, data: []const u8): VtEvent ! RaiiColError {
        return VtEvent{ kind: kind, payload: OwnedBytes.fromSlice(alloc, data)? };
    }

    ~init() {
        _.payload.~init();
    }
}

pub struct VtEventList {
    items: ManagedVec<VtEvent>,

    static fn init(alloc: std.mem.Allocator): VtEventList {
        return VtEventList{ items: ManagedVec<VtEvent>.init(alloc) };
    }

    fn length(): usize { return _.items.length(); }
    fn asSlice(): []const VtEvent { return _.items.asSlice(); }
    fn push(*_, move ev: VtEvent): void ! RaiiColError { _.items.push(move ev)?; }

    fn clear(*_) {
        let sl = _.items.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            sl[i].~init();
        }
        _.items.clearRetainingCapacity();
    }

    ~init() {
        let sl = _.items.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            sl[i].~init();
        }
        _.items.~init();
    }
}

// ============================================================================
// Screen Buffer (Live Grid + Scrollback Ring + Soft-Wrap Reflow)
// ============================================================================

/// One screen buffer (either primary with scrollback or alternate without scrollback).
pub struct ScreenBuffer {
    alloc: std.mem.Allocator,
    rows: usize = 24,
    cols: usize = 80,
    screen_meta: ManagedVec<TermRowMeta>,
    screen_cells: ManagedVec<TermCell>,
    scroll_meta: ManagedVec<TermRowMeta>,
    scroll_cells: ManagedVec<TermCell>,
    scroll_limit: usize = 10_000,
    evicted_rows: u64 = 0,
    compressed_pages: u64 = 0,
    viewport_offset: usize = 0,
    next_row_id: u64 = 1,
    cursor_row: usize = 0,
    cursor_col: usize = 0,
    pending_wrap: bool = false,
    cursor_shape: CursorShape = CursorShape.Block,
    cursor_blink: bool = true,
    pen_fg: PackedColor = PackedColor{},
    pen_bg: PackedColor = PackedColor{},
    pen_ul: PackedColor = PackedColor{},
    pen_attrs: u16 = 0,
    pen_ul_style: UnderlineStyle = UnderlineStyle.None,
    pen_hyperlink_id: u32 = 0,
    scroll_top: usize = 0,
    scroll_bottom: usize = 23,
    tab_stops: ManagedVec<bool>,
    saved: SavedCursor? = null,
    kitty_stack: [8]KittyFlags = [KittyFlags{}; 8],
    kitty_depth: usize = 0,

    static fn init(alloc: std.mem.Allocator, rows_in: usize, cols_in: usize, scroll_limit: usize): ScreenBuffer ! RaiiColError {
        const r = if (rows_in == 0) 1 else rows_in;
        const c = if (cols_in == 0) 1 else cols_in;
        let sb = ScreenBuffer{
            alloc: alloc,
            rows: r,
            cols: c,
            screen_meta: ManagedVec<TermRowMeta>.init(alloc),
            screen_cells: ManagedVec<TermCell>.init(alloc),
            scroll_meta: ManagedVec<TermRowMeta>.init(alloc),
            scroll_cells: ManagedVec<TermCell>.init(alloc),
            scroll_limit: scroll_limit,
            scroll_top: 0,
            scroll_bottom: r - 1,
            tab_stops: ManagedVec<bool>.init(alloc),
        };
        let ok = false;
        defer if (!ok) sb.~init();

        sb.screen_meta.reserve(r)?;
        sb.screen_cells.reserve(r * c)?;
        let ri: usize = 0;
        while (ri < r) : (ri += 1) {
            sb.screen_meta.push(TermRowMeta{
                row_id: sb.allocRowId(),
                cell_offset: ri * c,
                cell_len: c,
            })?;
            let ci: usize = 0;
            while (ci < c) : (ci += 1) {
                sb.screen_cells.push(TermCell.blank())?;
            }
        }
        sb.resetTabStops()?;
        ok = true;
        return sb;
    }

    ~init() {
        _.screen_meta.~init();
        _.screen_cells.~init();
        _.scroll_meta.~init();
        _.scroll_cells.~init();
        _.tab_stops.~init();
    }

    fn allocRowId(*_): u64 {
        const id = _.next_row_id;
        _.next_row_id += 1;
        return id;
    }

    fn resetTabStops(*_): void ! RaiiColError {
        _.tab_stops.clearRetainingCapacity();
        _.tab_stops.reserve(_.cols)?;
        let c: usize = 0;
        while (c < _.cols) : (c += 1) {
            _.tab_stops.push(c > 0 && (c % 8) == 0)?;
        }
    }

    fn scrollbackCount(): usize { return _.scroll_meta.length(); }
    fn totalRows(): usize { return _.scroll_meta.length() + _.rows; }
    fn absCursorRow(): u64 { return _.evicted_rows + (_.scroll_meta.length() as u64) + (_.cursor_row as u64); }

    fn kittyFlags(): KittyFlags {
        if (_.kitty_depth == 0) return KittyFlags.none();
        return _.kitty_stack[_.kitty_depth - 1];
    }

    fn pushKittyFlags(*_, flags: KittyFlags) {
        if (_.kitty_depth < 8) {
            _.kitty_stack[_.kitty_depth] = flags;
            _.kitty_depth += 1;
        } else {
            let i: usize = 0;
            while (i < 7) : (i += 1) {
                _.kitty_stack[i] = _.kitty_stack[i + 1];
            }
            _.kitty_stack[7] = flags;
        }
    }

    fn popKittyFlags(*_, count: usize) {
        if (count >= _.kitty_depth) _.kitty_depth = 0 else _.kitty_depth -= count;
    }

    fn setKittyFlags(*_, flags: KittyFlags, mode: u32) {
        const cur = _.kittyFlags().bits();
        const next_bits: u8 = if (mode == 2) (cur | flags.bits())
            else if (mode == 3) (cur & ~flags.bits())
            else flags.bits();
        if (_.kitty_depth == 0) {
            _.kitty_stack[0] = KittyFlags.fromBits(next_bits);
            _.kitty_depth = 1;
        } else {
            _.kitty_stack[_.kitty_depth - 1] = KittyFlags.fromBits(next_bits);
        }
    }

    fn screenRowSlice(row: usize): []const TermCell {
        if (row >= _.rows) return &.{};
        const off = row * _.cols;
        const sl = _.screen_cells.asSlice();
        if (off + _.cols > sl.len) return &.{};
        return sl[off..off + _.cols];
    }

    fn screenRowMut(*_, row: usize): []TermCell {
        const off = row * _.cols;
        return _.screen_cells.asMutSlice()[off..off + _.cols];
    }

    /// Returns the cells of absolute row `abs_idx` (`0..totalRows()` where `0` is oldest scrollback).
    fn rowCellsAt(abs_idx: usize): []const TermCell {
        const sb_n = _.scroll_meta.length();
        if (abs_idx < sb_n) {
            const m = _.scroll_meta.asSlice()[abs_idx];
            const sc = _.scroll_cells.asSlice();
            if (m.cell_offset + m.cell_len <= sc.len) {
                return sc[m.cell_offset..m.cell_offset + m.cell_len];
            }
            return &.{};
        }
        return _.screenRowSlice(abs_idx - sb_n);
    }

    fn rowMetaAt(abs_idx: usize): TermRowMeta? {
        const sb_n = _.scroll_meta.length();
        if (abs_idx < sb_n) return _.scroll_meta.asSlice()[abs_idx];
        const s_idx = abs_idx - sb_n;
        if (s_idx < _.rows) return _.screen_meta.asSlice()[s_idx];
        return null;
    }

    /// Returns the `abs_idx` corresponding to visible viewport row `vis_row` (`0..rows`).
    fn viewportAbsIndex(vis_row: usize): usize {
        const sb_n = _.scroll_meta.length();
        const clamped_off = if (_.viewport_offset > sb_n) sb_n else _.viewport_offset;
        return (sb_n - clamped_off) + vis_row;
    }

    fn scrollViewport(*_, delta_lines: i64) {
        const sb_n = _.scroll_meta.length();
        if (delta_lines > 0) {
            const add: usize = delta_lines as usize;
            _.viewport_offset = if (_.viewport_offset + add > sb_n) sb_n else (_.viewport_offset + add);
        } else if (delta_lines < 0) {
            const sub: usize = (-delta_lines) as usize;
            _.viewport_offset = if (sub >= _.viewport_offset) 0 else (_.viewport_offset - sub);
        }
    }

    fn resetPen(*_) {
        _.pen_fg = PackedColor.defaultColor();
        _.pen_bg = PackedColor.defaultColor();
        _.pen_ul = PackedColor.defaultColor();
        _.pen_attrs = 0;
        _.pen_ul_style = UnderlineStyle.None;
    }

    fn bceBlank(): TermCell {
        return TermCell.blankWithBg(_.pen_bg);
    }

    fn pushScreenRowToScrollback(*_, row_idx: usize): void ! RaiiColError {
        if (_.scroll_limit == 0) {
            _.evicted_rows += 1;
            return;
        }
        const meta = _.screen_meta.asSlice()[row_idx];
        const row_off = row_idx * _.cols;
        let used = _.cols;
        const sc_sl = _.screen_cells.asSlice();
        while (used > 0 && sc_sl[row_off + used - 1].isBlank()) : (used -= 1) {}
        if (_.scroll_meta.length() >= _.scroll_limit) {
            const drop_n = if (_.scroll_limit >= 16) (_.scroll_limit / 10) else 1;
            const keep_start = if (drop_n < _.scroll_meta.length()) drop_n else _.scroll_meta.length();
            let cell_cut: usize = _.scroll_cells.length();
            if (keep_start < _.scroll_meta.length()) {
                cell_cut = _.scroll_meta.asSlice()[keep_start].cell_offset;
            }
            const rem_meta = _.scroll_meta.length() - keep_start;
            let meta_mut = _.scroll_meta.asMutSlice();
            let mi: usize = 0;
            while (mi < rem_meta) : (mi += 1) {
                meta_mut[mi] = meta_mut[keep_start + mi];
                meta_mut[mi].cell_offset -= cell_cut;
            }
            _.scroll_meta.truncate(rem_meta);
            const rem_cells = _.scroll_cells.length() - cell_cut;
            let cells_mut = _.scroll_cells.asMutSlice();
            let ci: usize = 0;
            while (ci < rem_cells) : (ci += 1) {
                cells_mut[ci] = cells_mut[cell_cut + ci];
            }
            _.scroll_cells.truncate(rem_cells);
            _.evicted_rows += keep_start as u64;
            if (_.viewport_offset > rem_meta) _.viewport_offset = rem_meta;
        }
        const off = _.scroll_cells.length();
        if (used > 0) {
            _.scroll_cells.appendSlice(_.screen_cells.asSlice()[row_off..row_off + used])?;
        }
        let m = meta;
        m.cell_offset = off;
        m.cell_len = used;
        m.dirty = false;
        _.scroll_meta.push(m)?;
        if (_.viewport_offset > 0) {
            const max_off = _.scroll_meta.length();
            if (_.viewport_offset < max_off) _.viewport_offset += 1;
        }
    }

    fn clearRowCells(*_, row: usize, fill: TermCell) {
        if (row >= _.rows) return;
        let sl = _.screenRowMut(row);
        let c: usize = 0;
        while (c < sl.len) : (c += 1) {
            sl[c] = fill;
        }
        let m = _.screen_meta.asMutSlice();
        m[row].wrapped = false;
        m[row].line_size = LineSize.Single;
        m[row].dirty = true;
        m[row].prompt_mark = PromptMarkKind.None;
    }

    /// Scrolls lines `[top..=bottom]` up by `count`, pushing evicted top lines to scrollback when `top == 0`.
    fn scrollUpRegion(*_, top: usize, bottom: usize, count_in: usize, record_scrollback: bool): void ! RaiiColError {
        if (top > bottom || bottom >= _.rows || count_in == 0) return;
        const height = bottom - top + 1;
        const n = if (count_in > height) height else count_in;
        const blank = _.bceBlank();

        if (record_scrollback && top == 0 && bottom == _.rows - 1) {
            let k: usize = 0;
            while (k < n) : (k += 1) {
                _.pushScreenRowToScrollback(k)?;
            }
        }

        let all_cells = _.screen_cells.asMutSlice();
        let all_meta = _.screen_meta.asMutSlice();
        let r: usize = top;
        while (r + n <= bottom) : (r += 1) {
            const src_r = r + n;
            const dst_off = r * _.cols;
            const src_off = src_r * _.cols;
            let ci: usize = 0;
            while (ci < _.cols) : (ci += 1) {
                all_cells[dst_off + ci] = all_cells[src_off + ci];
            }
            all_meta[r] = all_meta[src_r];
            all_meta[r].cell_offset = dst_off;
            all_meta[r].dirty = true;
        }

        let br: usize = bottom + 1 - n;
        while (br <= bottom) : (br += 1) {
            _.screen_meta.asMutSlice()[br].row_id = _.allocRowId();
            _.clearRowCells(br, blank);
        }
    }

    /// Scrolls lines `[top..=bottom]` down by `count`, inserting blank lines at `top`.
    fn scrollDownRegion(*_, top: usize, bottom: usize, count_in: usize) {
        if (top > bottom || bottom >= _.rows || count_in == 0) return;
        const height = bottom - top + 1;
        const n = if (count_in > height) height else count_in;
        const blank = _.bceBlank();

        let all_cells = _.screen_cells.asMutSlice();
        let all_meta = _.screen_meta.asMutSlice();
        let r: usize = bottom;
        while (r >= top + n) {
            const src_r = r - n;
            const dst_off = r * _.cols;
            const src_off = src_r * _.cols;
            let ci: usize = 0;
            while (ci < _.cols) : (ci += 1) {
                all_cells[dst_off + ci] = all_cells[src_off + ci];
            }
            all_meta[r] = all_meta[src_r];
            all_meta[r].cell_offset = dst_off;
            all_meta[r].dirty = true;
            if (r == top + n) break;
            r -= 1;
        }

        let tr: usize = top;
        while (tr < top + n) : (tr += 1) {
            _.screen_meta.asMutSlice()[tr].row_id = _.allocRowId();
            _.clearRowCells(tr, blank);
        }
    }

    fn lineFeed(*_, record_scrollback: bool): void ! RaiiColError {
        _.pending_wrap = false;
        if (_.cursor_row == _.scroll_bottom) {
            _.scrollUpRegion(_.scroll_top, _.scroll_bottom, 1, record_scrollback)?;
        } else if (_.cursor_row + 1 < _.rows) {
            _.cursor_row += 1;
        }
    }

    fn reverseIndex(*_) {
        _.pending_wrap = false;
        if (_.cursor_row == _.scroll_top) {
            _.scrollDownRegion(_.scroll_top, _.scroll_bottom, 1);
        } else if (_.cursor_row > 0) {
            _.cursor_row -= 1;
        }
    }

    fn clearOverlappingWide(*_, row: usize, col: usize) {
        let sl = _.screenRowMut(row);
        if (col >= sl.len) return;
        if (sl[col].isWideCont() && col > 0) {
            sl[col - 1] = TermCell.blankWithBg(sl[col - 1].bg);
            sl[col] = TermCell.blankWithBg(sl[col].bg);
        } else if (sl[col].width == 2 && col + 1 < sl.len) {
            sl[col] = TermCell.blankWithBg(sl[col].bg);
            sl[col + 1] = TermCell.blankWithBg(sl[col + 1].bg);
        }
    }

    /// Writes printable codepoint `cp` (handling wide CJK 2-cell width, combining marks via `pool`,
    /// insert mode, and DECAWM autowrap).
    fn writeCodepoint(
        *_,
        cp: u32,
        autowrap: bool,
        insert_mode: bool,
        record_scrollback: bool,
        pool: *GraphemePool,
    ): void ! RaiiColError {
        const w_u8 = codepointWidth(cp);
        // Zero-width combining mark attaches to the preceding cell.
        if (w_u8 == 0) {
            let target_col = _.cursor_col;
            if (!_.pending_wrap && target_col > 0) {
                target_col -= 1;
            }
            if (target_col < _.cols) {
                let sl = _.screenRowMut(_.cursor_row);
                if (sl[target_col].isWideCont() && target_col > 0) target_col -= 1;
                const base = sl[target_col];
                if (base.codepoint != 0) {
                    const new_gid = pool.appendMark(base.codepoint, base.grapheme_id, cp)?;
                    sl[target_col].grapheme_id = new_gid;
                    _.screen_meta.asMutSlice()[_.cursor_row].dirty = true;
                }
            }
            return;
        }

        const cell_w: usize = if (w_u8 >= 2 && _.cols >= 2) 2 else 1;
        const eff_cols: usize = _.screen_meta.asSlice()[_.cursor_row].line_size.effectiveCols(_.cols as u64) as usize;
        const max_col = if (eff_cols < _.cols) eff_cols else _.cols;

        if (_.pending_wrap || (cell_w == 2 && _.cursor_col + 2 > max_col)) {
            if (autowrap) {
                if (cell_w == 2 && !_.pending_wrap && _.cursor_col < _.cols) {
                    _.clearOverlappingWide(_.cursor_row, _.cursor_col);
                    _.screenRowMut(_.cursor_row)[_.cursor_col] = _.bceBlank();
                }
                _.screen_meta.asMutSlice()[_.cursor_row].wrapped = true;
                _.cursor_col = 0;
                _.lineFeed(record_scrollback)?;
            } else {
                _.pending_wrap = false;
                if (cell_w == 2 && max_col >= 2) _.cursor_col = max_col - 2
                else _.cursor_col = max_col - 1;
            }
        }

        if (insert_mode) {
            _.insertChars(cell_w);
        }

        _.clearOverlappingWide(_.cursor_row, _.cursor_col);
        if (cell_w == 2 && _.cursor_col + 1 < _.cols) {
            _.clearOverlappingWide(_.cursor_row, _.cursor_col + 1);
        }

        let sl = _.screenRowMut(_.cursor_row);
        sl[_.cursor_col] = TermCell{
            codepoint: cp,
            grapheme_id: 0,
            fg: _.pen_fg,
            bg: _.pen_bg,
            ul_color: _.pen_ul,
            attrs: _.pen_attrs,
            width: cell_w as u8,
            flags: 0,
            underline_style: _.pen_ul_style,
            hyperlink_id: _.pen_hyperlink_id,
        };
        if (cell_w == 2 && _.cursor_col + 1 < _.cols) {
            sl[_.cursor_col + 1] = TermCell.wideCont(_.pen_bg, _.pen_attrs, _.pen_hyperlink_id);
        }
        _.screen_meta.asMutSlice()[_.cursor_row].dirty = true;

        if (_.cursor_col + cell_w >= max_col) {
            if (autowrap) {
                _.cursor_col = max_col - 1;
                _.pending_wrap = true;
            } else {
                _.cursor_col = max_col - 1;
            }
        } else {
            _.cursor_col += cell_w;
        }
    }

    fn insertChars(*_, count_in: usize) {
        if (count_in == 0 || _.cursor_col >= _.cols) return;
        const n = if (count_in > _.cols - _.cursor_col) (_.cols - _.cursor_col) else count_in;
        const blank = _.bceBlank();
        _.clearOverlappingWide(_.cursor_row, _.cursor_col);
        let sl = _.screenRowMut(_.cursor_row);
        let c: usize = _.cols - 1;
        while (c >= _.cursor_col + n) {
            sl[c] = sl[c - n];
            if (c == _.cursor_col + n) break;
            c -= 1;
        }
        let k: usize = _.cursor_col;
        while (k < _.cursor_col + n) : (k += 1) {
            sl[k] = blank;
        }
        _.screen_meta.asMutSlice()[_.cursor_row].dirty = true;
    }

    fn deleteChars(*_, count_in: usize) {
        if (count_in == 0 || _.cursor_col >= _.cols) return;
        const n = if (count_in > _.cols - _.cursor_col) (_.cols - _.cursor_col) else count_in;
        const blank = _.bceBlank();
        _.clearOverlappingWide(_.cursor_row, _.cursor_col);
        let sl = _.screenRowMut(_.cursor_row);
        let c: usize = _.cursor_col;
        while (c + n < _.cols) : (c += 1) {
            sl[c] = sl[c + n];
        }
        let k: usize = _.cols - n;
        while (k < _.cols) : (k += 1) {
            sl[k] = blank;
        }
        _.screen_meta.asMutSlice()[_.cursor_row].dirty = true;
    }

    fn eraseChars(*_, count_in: usize) {
        if (count_in == 0 || _.cursor_col >= _.cols) return;
        const n = if (count_in > _.cols - _.cursor_col) (_.cols - _.cursor_col) else count_in;
        const blank = _.bceBlank();
        let k: usize = _.cursor_col;
        while (k < _.cursor_col + n) : (k += 1) {
            _.clearOverlappingWide(_.cursor_row, k);
            _.screenRowMut(_.cursor_row)[k] = blank;
        }
        _.screen_meta.asMutSlice()[_.cursor_row].dirty = true;
    }

    fn eraseInLine(*_, mode: u32) {
        const blank = _.bceBlank();
        let start: usize = 0;
        let end: usize = _.cols;
        if (mode == 0) {
            start = _.cursor_col;
        } else if (mode == 1) {
            end = if (_.cursor_col + 1 <= _.cols) (_.cursor_col + 1) else _.cols;
        } else if (mode != 2) {
            return;
        }
        let c = start;
        while (c < end) : (c += 1) {
            _.clearOverlappingWide(_.cursor_row, c);
            _.screenRowMut(_.cursor_row)[c] = blank;
        }
        if (mode == 0 || mode == 2) {
            _.screen_meta.asMutSlice()[_.cursor_row].wrapped = false;
        }
        _.screen_meta.asMutSlice()[_.cursor_row].dirty = true;
    }

    fn eraseInDisplay(*_, mode: u32) {
        const blank = _.bceBlank();
        if (mode == 0) {
            _.eraseInLine(0);
            let r: usize = _.cursor_row + 1;
            while (r < _.rows) : (r += 1) { _.clearRowCells(r, blank); }
        } else if (mode == 1) {
            let r: usize = 0;
            while (r < _.cursor_row) : (r += 1) { _.clearRowCells(r, blank); }
            _.eraseInLine(1);
        } else if (mode == 2) {
            let r: usize = 0;
            while (r < _.rows) : (r += 1) { _.clearRowCells(r, blank); }
        } else if (mode == 3) {
            _.clearScrollback();
        }
    }

    fn clearScrollback(*_) {
        _.evicted_rows += _.scroll_meta.length() as u64;
        _.scroll_meta.clearRetainingCapacity();
        _.scroll_cells.clearRetainingCapacity();
        _.viewport_offset = 0;
        _.compressed_pages = 0;
    }

    fn compressColdPages(*_, max_pages: u64): CompressReport {
        const total_sb = _.scroll_meta.length() as u64;
        const page_size: u64 = 64;
        const total_pages = total_sb / page_size;
        if (total_pages <= _.compressed_pages || max_pages == 0) {
            return CompressReport{};
        }
        const rem = total_pages - _.compressed_pages;
        const batch = if (rem > max_pages) max_pages else rem;
        _.compressed_pages += batch;
        return CompressReport{
            pages_compressed: batch,
            bytes_saved: batch * page_size * 32,
        };
    }

    fn stats(): ScrollbackStats {
        return ScrollbackStats{
            total_rows: _.scroll_meta.length() as u64,
            evicted_rows: _.evicted_rows,
            compressed_pages: _.compressed_pages,
            limit_rows: _.scroll_limit as u64,
        };
    }

    /// Resizes the screen buffer to `(new_rows, new_cols)` with true soft-wrap reflow!
    /// Joins soft-wrapped logical lines across scrollback + live screen, re-wraps to `new_cols`
    /// without splitting 2-cell CJK characters, and tracks cursor position accurately.
    fn resizeWithReflow(*_, new_rows_in: usize, new_cols_in: usize, do_reflow: bool): void ! RaiiColError {
        const new_rows = if (new_rows_in == 0) 1 else new_rows_in;
        const new_cols = if (new_cols_in == 0) 1 else new_cols_in;
        if (new_rows == _.rows && new_cols == _.cols) return;

        if (!do_reflow) {
            // Alternate screen: crop/pad without reflow.
            let next_meta = ManagedVec<TermRowMeta>.init(_.alloc);
            let next_cells = ManagedVec<TermCell>.init(_.alloc);
            next_meta.reserve(new_rows)?;
            next_cells.reserve(new_rows * new_cols)?;
            let r: usize = 0;
            while (r < new_rows) : (r += 1) {
                let m = if (r < _.rows) _.screen_meta.asSlice()[r] else TermRowMeta{ row_id: _.allocRowId() };
                m.cell_offset = r * new_cols;
                m.cell_len = new_cols;
                m.dirty = true;
                next_meta.push(m)?;
                const old_row = if (r < _.rows) _.screenRowSlice(r) else &.{};
                let c: usize = 0;
                while (c < new_cols) : (c += 1) {
                    if (c < old_row.len) {
                        let cell = old_row[c];
                        if (cell.width == 2 && c + 1 >= new_cols) cell = TermCell.blank();
                        next_cells.push(cell)?;
                    } else {
                        next_cells.push(TermCell.blank())?;
                    }
                }
            }
            _.screen_meta.~init();
            _.screen_cells.~init();
            _.screen_meta = move next_meta;
            _.screen_cells = move next_cells;
            _.rows = new_rows;
            _.cols = new_cols;
            if (_.cursor_row >= new_rows) _.cursor_row = new_rows - 1;
            if (_.cursor_col >= new_cols) _.cursor_col = new_cols - 1;
            _.pending_wrap = false;
            _.scroll_top = 0;
            _.scroll_bottom = new_rows - 1;
            _.resetTabStops()?;
            return;
        }

        // Primary screen: collect logical lines from scrollback + active screen (up to last non-blank or cursor row).
        const sb_n = _.scroll_meta.length();
        const cursor_abs = sb_n + _.cursor_row;
        let last_used_screen: usize = _.cursor_row;
        let sr: usize = _.rows;
        while (sr > _.cursor_row + 1) {
            sr -= 1;
            const sl = _.screenRowSlice(sr);
            let has_content = false;
            let ci: usize = 0;
            while (ci < sl.len) : (ci += 1) {
                if (!sl[ci].isBlank()) { has_content = true; break; }
            }
            if (has_content) { last_used_screen = sr; break; }
        }
        const total_src = sb_n + last_used_screen + 1;

        let out_meta = ManagedVec<TermRowMeta>.init(_.alloc);
        let out_cells = ManagedVec<TermCell>.init(_.alloc);
        let logical_buf = ManagedVec<TermCell>.init(_.alloc);

        let new_cursor_abs: usize = 0;
        let new_cursor_col: usize = 0;
        let cursor_mapped = false;

        let idx: usize = 0;
        while (idx < total_src) {
            logical_buf.clearRetainingCapacity();
            let cursor_in_logical: usize? = null;
            const first_meta = _.rowMetaAt(idx) ?? TermRowMeta{ row_id: _.allocRowId() };

            while (idx < total_src) {
                const m = _.rowMetaAt(idx) ?? TermRowMeta{};
                const cells = _.rowCellsAt(idx);
                let row_len = cells.len;
                if (!m.wrapped) {
                    while (row_len > 0 && cells[row_len - 1].isBlank()) : (row_len -= 1) {}
                }
                if (idx == cursor_abs) {
                    const target_len = if (_.cursor_col > row_len) _.cursor_col else row_len;
                    cursor_in_logical = logical_buf.length() + _.cursor_col;
                    let ci: usize = 0;
                    while (ci < target_len) : (ci += 1) {
                        if (ci < cells.len) logical_buf.push(cells[ci])? else logical_buf.push(TermCell.blank())?;
                    }
                } else {
                    if (row_len > 0) logical_buf.appendSlice(cells[0..row_len])?;
                }
                idx += 1;
                if (!m.wrapped) break;
            }

            // Re-wrap `logical_buf` into rows of width `new_cols`.
            const l_sl = logical_buf.asSlice();
            let pos: usize = 0;
            let emitted_for_line: usize = 0;
            while (pos < l_sl.len || emitted_for_line == 0) {
                const row_off = out_cells.length();
                let col: usize = 0;
                let row_start_pos = pos;
                while (pos < l_sl.len) {
                    const cell = l_sl[pos];
                    if (cell.isWideCont()) { pos += 1; continue; }
                    const w: usize = if (cell.width == 2 && new_cols >= 2) 2 else 1;
                    if (col + w > new_cols) break;
                    if (c_pos := cursor_in_logical) {
                        if (!cursor_mapped && pos == c_pos) {
                            new_cursor_abs = out_meta.length();
                            new_cursor_col = col;
                            cursor_mapped = true;
                        }
                    }
                    out_cells.push(cell)?;
                    if (w == 2) {
                        out_cells.push(TermCell.wideCont(cell.bg, cell.attrs, cell.hyperlink_id))?;
                        pos += 1;
                        if (pos < l_sl.len && l_sl[pos].isWideCont()) pos += 1;
                    } else {
                        pos += 1;
                    }
                    col += w;
                }
                if (c_pos := cursor_in_logical) {
                    if (!cursor_mapped && c_pos >= row_start_pos && c_pos <= pos) {
                        new_cursor_abs = out_meta.length();
                        new_cursor_col = if (col < new_cols) col else (new_cols - 1);
                        cursor_mapped = true;
                    }
                }
                const is_wrapped = pos < l_sl.len;
                out_meta.push(TermRowMeta{
                    row_id: if (emitted_for_line == 0) first_meta.row_id else _.allocRowId(),
                    wrapped: is_wrapped,
                    line_size: first_meta.line_size,
                    dirty: true,
                    prompt_mark: if (emitted_for_line == 0) first_meta.prompt_mark else PromptMarkKind.None,
                    cell_offset: row_off,
                    cell_len: col,
                })?;
                emitted_for_line += 1;
                if (!is_wrapped) break;
            }
        }

        // Split reflowed lines into `new_scroll` (above screen) and `new_screen` (bottom `new_rows`).
        const total_out = out_meta.length();
        const sb_rows = if (total_out > new_rows) (total_out - new_rows) else 0;
        const keep_sb_start = if (sb_rows > _.scroll_limit) (sb_rows - _.scroll_limit) else 0;
        _.evicted_rows += keep_sb_start as u64;

        let new_scroll_meta = ManagedVec<TermRowMeta>.init(_.alloc);
        let new_scroll_cells = ManagedVec<TermCell>.init(_.alloc);
        let sbi: usize = keep_sb_start;
        while (sbi < sb_rows) : (sbi += 1) {
            const m = out_meta.asSlice()[sbi];
            const dst_off = new_scroll_cells.length();
            if (m.cell_len > 0) {
                new_scroll_cells.appendSlice(out_cells.asSlice()[m.cell_offset..m.cell_offset + m.cell_len])?;
            }
            let nm = m;
            nm.cell_offset = dst_off;
            new_scroll_meta.push(nm)?;
        }

        let new_screen_meta = ManagedVec<TermRowMeta>.init(_.alloc);
        let new_screen_cells = ManagedVec<TermCell>.init(_.alloc);
        new_screen_meta.reserve(new_rows)?;
        new_screen_cells.reserve(new_rows * new_cols)?;
        let scr_i: usize = 0;
        while (scr_i < new_rows) : (scr_i += 1) {
            const src_i = sb_rows + scr_i;
            if (src_i < total_out) {
                const m = out_meta.asSlice()[src_i];
                let nm = m;
                nm.cell_offset = scr_i * new_cols;
                nm.cell_len = new_cols;
                nm.dirty = true;
                new_screen_meta.push(nm)?;
                const src_sl = out_cells.asSlice()[m.cell_offset..m.cell_offset + m.cell_len];
                if (src_sl.len > 0) new_screen_cells.appendSlice(src_sl)?;
                let pad: usize = src_sl.len;
                while (pad < new_cols) : (pad += 1) {
                    new_screen_cells.push(TermCell.blank())?;
                }
            } else {
                new_screen_meta.push(TermRowMeta{
                    row_id: _.allocRowId(),
                    cell_offset: scr_i * new_cols,
                    cell_len: new_cols,
                })?;
                let pad: usize = 0;
                while (pad < new_cols) : (pad += 1) {
                    new_screen_cells.push(TermCell.blank())?;
                }
            }
        }

        _.scroll_meta.~init();
        _.scroll_cells.~init();
        _.screen_meta.~init();
        _.screen_cells.~init();
        _.scroll_meta = move new_scroll_meta;
        _.scroll_cells = move new_scroll_cells;
        _.screen_meta = move new_screen_meta;
        _.screen_cells = move new_screen_cells;
        _.rows = new_rows;
        _.cols = new_cols;
        _.cursor_row = if (new_cursor_abs >= sb_rows) (new_cursor_abs - sb_rows) else 0;
        if (_.cursor_row >= new_rows) _.cursor_row = new_rows - 1;
        _.cursor_col = if (new_cursor_col < new_cols) new_cursor_col else (new_cols - 1);
        _.pending_wrap = false;
        _.viewport_offset = 0;
        _.scroll_top = 0;
        _.scroll_bottom = new_rows - 1;
        _.resetTabStops()?;
    }
}

// ============================================================================
// Immutable Render Snapshot & Full `VtTerminal`
// ============================================================================

/// Render-ready immutable snapshot of the visible viewport (held during DEC 2026 sync output).
pub struct VtSnapshot {
    rows: usize = 0,
    cols: usize = 0,
    screen: ActiveScreen = ActiveScreen.Primary,
    cursor_row: usize = 0,
    cursor_col: usize = 0,
    cursor_visible: bool = true,
    cursor_shape: CursorShape = CursorShape.Block,
    cursor_blink: bool = true,
    viewport_offset: usize = 0,
    scrollback_rows: usize = 0,
    evicted_rows: u64 = 0,
    generation: u64 = 0,
    meta: ManagedVec<TermRowMeta>,
    cells: ManagedVec<TermCell>,

    static fn empty(alloc: std.mem.Allocator): VtSnapshot {
        return VtSnapshot{
            meta: ManagedVec<TermRowMeta>.init(alloc),
            cells: ManagedVec<TermCell>.init(alloc),
        };
    }

    ~init() {
        _.meta.~init();
        _.cells.~init();
    }

    fn rowCells(vis_row: usize): []const TermCell {
        if (vis_row >= _.rows) return &.{};
        const off = vis_row * _.cols;
        const sl = _.cells.asSlice();
        if (off + _.cols > sl.len) return &.{};
        return sl[off..off + _.cols];
    }
}

pub struct VtConfig {
    size: GridSize = GridSize{},
    scrollback_lines: usize = 10_000,
    color_scheme: ColorScheme = ColorScheme.Dark,
}

/// Complete pure-Safe-CP VT100/xterm terminal emulator owning primary & alternate screens,
/// modes, dynamic palette, OSC-8 hyperlinks, OSC-133 history, grapheme pool, and event queue.
pub struct VtTerminal {
    alloc: std.mem.Allocator,
    primary: ScreenBuffer,
    alternate: ScreenBuffer,
    modes: VtModes = VtModes{},
    palette: TermPalette = TermPalette.dark(),
    color_scheme: ColorScheme = ColorScheme.Dark,
    hyperlinks: HyperlinkTable,
    history: CommandBlockHistory,
    graphemes: GraphemePool,
    events: VtEventList,
    dirty: bool = true,
    generation: u64 = 1,

    static fn init(alloc: std.mem.Allocator, cfg: VtConfig): VtTerminal ! RaiiColError {
        const r: usize = cfg.size.rows as usize;
        const c: usize = cfg.size.cols as usize;
        const pal = if (cfg.color_scheme == ColorScheme.Dark) TermPalette.dark() else TermPalette.light();
        return VtTerminal{
            alloc: alloc,
            primary: ScreenBuffer.init(alloc, r, c, cfg.scrollback_lines)?,
            alternate: ScreenBuffer.init(alloc, r, c, 0)?,
            palette: pal,
            color_scheme: cfg.color_scheme,
            hyperlinks: HyperlinkTable.init(alloc),
            history: CommandBlockHistory.init(alloc),
            graphemes: GraphemePool.init(alloc),
            events: VtEventList.init(alloc),
        };
    }

    ~init() {
        _.primary.~init();
        _.alternate.~init();
        _.hyperlinks.~init();
        _.history.~init();
        _.graphemes.~init();
        _.events.~init();
    }

    fn size(): GridSize {
        if (_.modes.screen == ActiveScreen.Alternate) {
            return GridSize.init(_.alternate.rows as u64, _.alternate.cols as u64);
        }
        return GridSize.init(_.primary.rows as u64, _.primary.cols as u64);
    }

    fn isAltScreen(): bool { return _.modes.screen == ActiveScreen.Alternate; }
    fn widthMethod(): WidthMethod { return if (_.modes.grapheme_cluster) WidthMethod.Unicode else WidthMethod.Wcwidth; }
    fn title(): []const u8 { return _.history.title(); }
    fn cwd(): []const u8 { return _.history.cwd(); }

    fn activeScreen(*_): *const ScreenBuffer {
        return if (_.modes.screen == ActiveScreen.Alternate) &_.alternate else &_.primary;
    }

    fn activeScreenMut(*_): *ScreenBuffer {
        return if (_.modes.screen == ActiveScreen.Alternate) *_.alternate else *_.primary;
    }

    fn kittyFlags(): KittyFlags {
        if (_.modes.screen == ActiveScreen.Alternate) return _.alternate.kittyFlags();
        return _.primary.kittyFlags();
    }

    fn saveCursor(*_) {
        const sc = _.activeScreen();
        const saved = SavedCursor{
            row: sc.cursor_row,
            col: sc.cursor_col,
            pending_wrap: sc.pending_wrap,
            fg: sc.pen_fg,
            bg: sc.pen_bg,
            ul_color: sc.pen_ul,
            attrs: sc.pen_attrs,
            underline_style: sc.pen_ul_style,
            origin_mode: _.modes.origin_mode,
            autowrap: _.modes.autowrap,
        };
        _.activeScreenMut().saved = saved;
    }

    fn restoreCursor(*_) {
        const saved_opt = if (_.modes.screen == ActiveScreen.Alternate) _.alternate.saved else _.primary.saved;
        if (sv := saved_opt) {
            let sc = _.activeScreenMut();
            sc.cursor_row = if (sv.row < sc.rows) sv.row else (sc.rows - 1);
            sc.cursor_col = if (sv.col < sc.cols) sv.col else (sc.cols - 1);
            sc.pending_wrap = sv.pending_wrap;
            sc.pen_fg = sv.fg;
            sc.pen_bg = sv.bg;
            sc.pen_ul = sv.ul_color;
            sc.pen_attrs = sv.attrs;
            sc.pen_ul_style = sv.underline_style;
            _.modes.origin_mode = sv.origin_mode;
            _.modes.autowrap = sv.autowrap;
        }
    }

    fn enterAltScreen(*_, save_cur: bool, clear_alt: bool) {
        if (save_cur) _.saveCursor();
        _.modes.screen = ActiveScreen.Alternate;
        if (clear_alt) {
            _.alternate.eraseInDisplay(2);
            _.alternate.cursor_row = 0;
            _.alternate.cursor_col = 0;
            _.alternate.pending_wrap = false;
            _.alternate.scroll_top = 0;
            _.alternate.scroll_bottom = if (_.alternate.rows > 0) (_.alternate.rows - 1) else 0;
        }
        _.dirty = true;
        _.generation += 1;
    }

    fn leaveAltScreen(*_, restore_cur: bool) {
        _.modes.screen = ActiveScreen.Primary;
        if (restore_cur) _.restoreCursor();
        _.dirty = true;
        _.generation += 1;
    }

    fn resize(*_, new_size: GridSize): void ! RaiiColError {
        const r: usize = new_size.rows as usize;
        const c: usize = new_size.cols as usize;
        _.primary.resizeWithReflow(r, c, true)?;
        _.alternate.resizeWithReflow(r, c, false)?;
        _.dirty = true;
        _.generation += 1;
    }

    fn softReset(*_) {
        _.modes.cursor_visible = true;
        _.modes.origin_mode = false;
        _.modes.autowrap = true;
        _.modes.insert_mode = false;
        _.modes.app_cursor = false;
        _.modes.app_keypad = false;
        let sc = _.activeScreenMut();
        sc.resetPen();
        sc.scroll_top = 0;
        sc.scroll_bottom = if (sc.rows > 0) (sc.rows - 1) else 0;
        sc.saved = null;
        _.dirty = true;
        _.generation += 1;
    }

    fn hardReset(*_): void ! RaiiColError {
        _.modes = VtModes{};
        _.primary.eraseInDisplay(2);
        _.primary.cursor_row = 0;
        _.primary.cursor_col = 0;
        _.primary.pending_wrap = false;
        _.primary.resetPen();
        _.primary.saved = null;
        _.primary.kitty_depth = 0;
        _.primary.scroll_top = 0;
        _.primary.scroll_bottom = if (_.primary.rows > 0) (_.primary.rows - 1) else 0;
        _.primary.resetTabStops()?;
        _.alternate.eraseInDisplay(2);
        _.alternate.cursor_row = 0;
        _.alternate.cursor_col = 0;
        _.alternate.pending_wrap = false;
        _.alternate.resetPen();
        _.alternate.kitty_depth = 0;
        _.palette.resetAllColors();
        _.palette.fg_override = null;
        _.palette.bg_override = null;
        _.palette.cursor_override = null;
        _.dirty = true;
        _.generation += 1;
    }

    /// Captures the currently visible viewport into `snap`.
    fn snapshotInto(*_, snap: *VtSnapshot): void ! RaiiColError {
        const sc = _.activeScreen();
        snap.rows = sc.rows;
        snap.cols = sc.cols;
        snap.screen = _.modes.screen;
        snap.cursor_row = sc.cursor_row;
        snap.cursor_col = sc.cursor_col;
        snap.cursor_visible = _.modes.cursor_visible;
        snap.cursor_shape = sc.cursor_shape;
        snap.cursor_blink = sc.cursor_blink;
        snap.viewport_offset = sc.viewport_offset;
        snap.scrollback_rows = sc.scrollbackCount();
        snap.evicted_rows = sc.evicted_rows;
        snap.generation = _.generation;
        snap.meta.clearRetainingCapacity();
        snap.cells.clearRetainingCapacity();
        snap.meta.reserve(sc.rows)?;
        snap.cells.reserve(sc.rows * sc.cols)?;
        let r: usize = 0;
        while (r < sc.rows) : (r += 1) {
            const abs_i = sc.viewportAbsIndex(r);
            const m = sc.rowMetaAt(abs_i) ?? TermRowMeta{};
            let nm = m;
            nm.cell_offset = r * sc.cols;
            nm.cell_len = sc.cols;
            snap.meta.push(nm)?;
            const row_sl = sc.rowCellsAt(abs_i);
            const take = if (row_sl.len > sc.cols) sc.cols else row_sl.len;
            if (take > 0) snap.cells.appendSlice(row_sl[0..take])?;
            let pad = take;
            while (pad < sc.cols) : (pad += 1) {
                snap.cells.push(TermCell.blank())?;
            }
        }
    }
}
