// Origin: Ported from _ref/blood/pkg/ui/terminal/session.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure functional-core terminal pane controller (`PaneState`): zero I/O, zero `unsafe`,
// driving `VtTerminal` + `VtParser` + `VtSnapshot`, DEC 2026 sync-output 1s hold, 530ms cursor
// blink with 60s idle stop, 50ms resize/find debounce, 3s idle scrollback compression, mouse
// tracking vs Shift-bypass selection, Shift-click extension, drag edge auto-scroll, alt-scroll,
// safe-paste confirmation, find bar, OSC-8/auto-link hover & click, OSC-133 prompt jumps, and IME.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { FACE_MONO, isFiniteF32 } from "../gpu/abi.cp";
import { WidthMethod } from "../tokens/index.cp";
import { Rgb, TermPalette, TermTheme, ThemeKind } from "./theme.cp";
import {
    CellMetrics, ClickKind, GridSize, HostPlatform, KeyAction, KeyEncodeConfig, KeyEvent, KeyKind,
    KeyMods, MouseButton, MouseEvent, MouseEventKind, MouseTrackingMode, OptionAsAlt, PaneInput,
    PaneInputTag, PixelSize, TermKey, encodeBracketedPaste, encodeColorSchemeReport,
    encodeFocusEvent, encodeInBandResize, encodeKeyEvent, encodeMouseEvent,
} from "./input.cp";
import {
    HoverLink, LinkKind, LinkTarget, LogicalLineMap, isSafeUriScheme,
} from "./links.cp";
import {
    ActiveScreen, BidiDirection, ColorScheme, CompressReport, ScrollbackStats, VtConfig,
    VtEventKind, VtSnapshot, VtTerminal,
} from "./sessionState.cp";
import { VtParser, feedVtBytes, mayEnableSyncOutput } from "./sessionParser.cp";
import {
    AbsPoint, SearchMatch, Selection, SelectionKind, expandLineSelection, expandWordSelection,
    extractLogicalLine, extractSelectionHtml, extractSelectionText, searchScrollback,
} from "./sessionSelection.cp";

// ============================================================================
// Timing & Behavioral Constants
// ============================================================================

const BLINK_PERIOD_NS: u64 = 530_000_000;
const BLINK_IDLE_STOP_NS: u64 = 60_000_000_000;
pub const SYNC_HOLD_MAX_NS: u64 = 1_000_000_000;
const RESIZE_DEBOUNCE_NS: u64 = 50_000_000;
const FIND_DEBOUNCE_NS: u64 = 50_000_000;
pub const DEFAULT_SCROLLBACK_LINES: usize = 10_000;
pub const DEFAULT_FONT_SIZE_PT: f32 = 13.0;
const MAX_ALT_SCROLL_ARROWS: u64 = 60;
const MAX_LOCAL_SCROLL: i64 = 1_000;
const COMPRESS_INTERVAL_NS: u64 = 20_000_000;
const COMPRESS_BATCH_PAGES: u64 = 2;
const FIND_PREFILL_MAX_BYTES: usize = 200;
const PUBLISHED_HTML_MAX_BYTES: usize = 65_536;
pub const IDLE_COMPRESS_NS: u64 = 3_000_000_000;
pub const EDGE_SCROLL_MARGIN_PT: f32 = 30.0;
pub const EDGE_SCROLL_INTERVAL_NS: u64 = 50_000_000;
pub const EDGE_SCROLL_MAX_LINES: u64 = 3;

// ============================================================================
// Overlays, Drag State, IME & Outbound `PaneAction`
// ============================================================================

pub enum OverlayKind: u8 {
    None = 0,
    Find = 1,
    SafePaste = 2,
}

pub struct FindBar {
    query: OwnedBytes,
    matches: ManagedVec<SearchMatch>,
    active: usize = 0,
    case_sensitive: bool = false,
    all_selected: bool = false,

    static fn init(alloc: std.mem.Allocator): FindBar {
        return FindBar{
            query: OwnedBytes.init(alloc),
            matches: ManagedVec<SearchMatch>.init(alloc),
        };
    }

    ~init() {
        _.query.~init();
        _.matches.~init();
    }

    fn reset(*_) {
        _.query.clearRetainingCapacity();
        _.matches.clearRetainingCapacity();
        _.active = 0;
        _.all_selected = false;
    }
}

pub struct SafePastePrompt {
    text: OwnedBytes,
    line_count: u64 = 0,
    has_control: bool = false,
    has_bracket_end: bool = false,
    presented: bool = false,

    static fn init(alloc: std.mem.Allocator): SafePastePrompt {
        return SafePastePrompt{ text: OwnedBytes.init(alloc) };
    }

    ~init() {
        _.text.~init();
    }

    fn clear(*_) {
        _.text.clearRetainingCapacity();
        _.line_count = 0;
        _.has_control = false;
        _.has_bracket_end = false;
        _.presented = false;
    }
}

pub enum DragStateKind: u8 {
    None = 0,
    LocalSelecting = 1,
    ForwardedMouse = 2,
    Scrollbar = 3,
    Overlay = 4,
}

pub struct DragState {
    kind: DragStateKind = DragStateKind.None,
    anchor: AbsPoint = AbsPoint{},
    screen: ActiveScreen = ActiveScreen.Primary,
    sel_kind: SelectionKind = SelectionKind.Char,
    moved: bool = false,
    button: MouseButton = MouseButton.None,
    grab_offset_pt: f32 = 0.0,
}

pub struct ImeState {
    active: bool = false,
    text: OwnedBytes,
    cursor: u64 = 0,

    static fn init(alloc: std.mem.Allocator): ImeState {
        return ImeState{ text: OwnedBytes.init(alloc) };
    }

    ~init() {
        _.text.~init();
    }

    fn clear(*_) {
        _.active = false;
        _.text.clearRetainingCapacity();
        _.cursor = 0;
    }
}

pub enum PaneActionKind: u8 {
    SendBytes = 0,
    ResizePty = 1,
    CopyText = 2,
    OpenLink = 3,
    RequestPaste = 4,
    Bell = 5,
    TitleChanged = 6,
    CwdChanged = 7,
    OscExt = 8,
    TmuxControl = 9,
}

/// Outbound side effect emitted by `PaneState` for the host/transport layer to execute.
pub struct PaneAction {
    kind: PaneActionKind = PaneActionKind.Bell,
    bytes: OwnedBytes,
    resize_size: GridSize = GridSize{},
    resize_pixels: PixelSize? = null,
    link_kind: LinkKind = LinkKind.Url,
    link_line: u64? = null,
    link_col: u64? = null,

    static fn simple(alloc: std.mem.Allocator, kind: PaneActionKind): PaneAction {
        return PaneAction{ kind: kind, bytes: OwnedBytes.init(alloc) };
    }

    static fn withBytes(alloc: std.mem.Allocator, kind: PaneActionKind, data: []const u8): PaneAction ! RaiiColError {
        return PaneAction{ kind: kind, bytes: OwnedBytes.fromSlice(alloc, data)? };
    }

    static fn resizePty(alloc: std.mem.Allocator, size: GridSize, pixels: PixelSize?): PaneAction {
        return PaneAction{
            kind: PaneActionKind.ResizePty,
            bytes: OwnedBytes.init(alloc),
            resize_size: size,
            resize_pixels: pixels,
        };
    }

    static fn openLink(alloc: std.mem.Allocator, target: LinkTarget): PaneAction ! RaiiColError {
        return PaneAction{
            kind: PaneActionKind.OpenLink,
            bytes: OwnedBytes.fromSlice(alloc, target.uriOrPath())?,
            link_kind: target.kind,
            link_line: target.line,
            link_col: target.col,
        };
    }

    fn clone(alloc: std.mem.Allocator): PaneAction ! RaiiColError {
        return PaneAction{
            kind: _.kind,
            bytes: OwnedBytes.fromSlice(alloc, _.bytes.asSlice())?,
            resize_size: _.resize_size,
            resize_pixels: _.resize_pixels,
            link_kind: _.link_kind,
            link_line: _.link_line,
            link_col: _.link_col,
        };
    }

    fn payload(): []const u8 { return _.bytes.asSlice(); }

    ~init() {
        _.bytes.~init();
    }
}

pub struct PaneActionList {
    items: ManagedVec<PaneAction>,

    static fn init(alloc: std.mem.Allocator): PaneActionList {
        return PaneActionList{ items: ManagedVec<PaneAction>.init(alloc) };
    }

    fn length(): usize { return _.items.length(); }
    fn isEmpty(): bool { return _.items.isEmpty(); }
    fn asSlice(): []const PaneAction { return _.items.asSlice(); }
    fn push(*_, move act: PaneAction): void ! RaiiColError { _.items.push(move act)?; }

    fn clear(*_) {
        let sl = _.items.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { sl[i].~init(); }
        _.items.clearRetainingCapacity();
    }

    ~init() {
        let sl = _.items.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { sl[i].~init(); }
        _.items.~init();
    }
}

/// Default `Option`/`Alt` handling: `None` on macOS, `Both` on Linux/Windows.
pub fn defaultOptionAsAlt(platform: HostPlatform): OptionAsAlt {
    return if (platform == HostPlatform.MacOs) OptionAsAlt.None else OptionAsAlt.Both;
}

// ============================================================================
// Pure Functional-Core `PaneState` Controller
// ============================================================================

pub struct PaneState {
    alloc: std.mem.Allocator,
    term: VtTerminal,
    parser: VtParser,
    snap: VtSnapshot,
    snap_palette: TermPalette = TermPalette.dark(),
    snap_theme: TermTheme = TermTheme.dark(),
    snap_dirty: bool = false,
    theme: TermTheme = TermTheme.dark(),
    theme_kind: ThemeKind = ThemeKind.Dark,
    metrics: CellMetrics = CellMetrics{},
    view_width_pt: f32 = 692.0,
    view_h_pt: f32 = 448.0,
    selection: Selection? = null,
    focused: bool = true,
    overlay_kind: OverlayKind = OverlayKind.None,
    find_bar: FindBar,
    safe_paste: SafePastePrompt,
    find_dirty: bool = false,
    find_dirty_since_ns: u64 = 0,
    drag: DragState = DragState{},
    drag_last_x_pt: f32 = 0.0,
    drag_last_y_pt: f32 = 0.0,
    last_edge_scroll_ns: u64? = null,
    last_mouse_col: u64? = null,
    last_mouse_row: u64? = null,
    hover: HoverLink? = null,
    ime: ImeState,
    password_input: bool = false,
    last_activity_ns: u64 = 0,
    blink_epoch_ns: u64 = 0,
    cursor_blink_on: bool = true,
    compress_pending: bool = false,
    last_compress_ns: u64? = null,
    last_tick_compressed: u64 = 0,
    sync_hold_since_ns: u64? = null,
    pending_resize: GridSize? = null,
    pending_resize_at_ns: u64? = null,
    platform: HostPlatform = HostPlatform.Other,
    option_as_alt: OptionAsAlt = OptionAsAlt.Both,
    min_contrast: f32 = 1.0,
    font_size_pt: f32 = DEFAULT_FONT_SIZE_PT,
    scrollback_lines: usize = DEFAULT_SCROLLBACK_LINES,
    mono_face: u8 = FACE_MONO,
    bold_face: u8 = FACE_MONO,
    italic_face: u8 = FACE_MONO,
    bold_italic_face: u8 = FACE_MONO,
    color_emoji_icons: bool = false,
    bg_alpha: f32 = 1.0,
    dim_alpha: f32 = 0.0,
    cursor_blink_enabled: bool = true,
    copy_on_select: bool = false,
    bidi_enabled: bool = false,
    bidi_direction: BidiDirection = BidiDirection.Ltr,
    published_title: OwnedBytes,
    published_cwd: OwnedBytes,
    dirty: bool = true,

    static fn init(alloc: std.mem.Allocator, rows: u64, cols: u64, kind: ThemeKind): PaneState ! RaiiColError {
        return PaneState.withScrollback(alloc, rows, cols, kind, DEFAULT_SCROLLBACK_LINES, HostPlatform.current());
    }

    static fn withPlatform(alloc: std.mem.Allocator, rows: u64, cols: u64, kind: ThemeKind, platform: HostPlatform): PaneState ! RaiiColError {
        return PaneState.withScrollback(alloc, rows, cols, kind, DEFAULT_SCROLLBACK_LINES, platform);
    }

    static fn withScrollback(
        alloc: std.mem.Allocator,
        rows_in: u64,
        cols_in: u64,
        kind: ThemeKind,
        scrollback_lines: usize,
        platform: HostPlatform,
    ): PaneState ! RaiiColError {
        const size = GridSize.init(rows_in, cols_in);
        const scheme = if (kind == ThemeKind.Dark) ColorScheme.Dark else ColorScheme.Light;
        let term = VtTerminal.init(alloc, VtConfig{
            size: size,
            scrollback_lines: scrollback_lines,
            color_scheme: scheme,
        })?;
        const theme = TermTheme.forKind(kind);
        term.palette = TermPalette.fromTheme(theme);
        let snap = VtSnapshot.empty(alloc);
        term.snapshotInto(*snap)?;
        term.dirty = false;
        const metrics = CellMetrics.defaultMono();
        return PaneState{
            alloc: alloc,
            term: move term,
            parser: VtParser.init(alloc),
            snap: move snap,
            snap_palette: TermPalette.fromTheme(theme),
            snap_theme: theme,
            theme: theme,
            theme_kind: kind,
            metrics: metrics,
            view_width_pt: (size.cols as f32) * metrics.cell_w + metrics.pad_x * 2.0,
            view_h_pt: (size.rows as f32) * metrics.cell_h + metrics.pad_y * 2.0,
            find_bar: FindBar.init(alloc),
            safe_paste: SafePastePrompt.init(alloc),
            ime: ImeState.init(alloc),
            platform: platform,
            option_as_alt: defaultOptionAsAlt(platform),
            scrollback_lines: scrollback_lines,
            published_title: OwnedBytes.init(alloc),
            published_cwd: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.term.~init();
        _.parser.~init();
        _.snap.~init();
        _.find_bar.~init();
        _.safe_paste.~init();
        if (_.hover != null) {
            let h = move _.hover.?;
            h.~init();
            _.hover = null;
        }
        _.ime.~init();
        _.published_title.~init();
        _.published_cwd.~init();
    }

    fn clearHover(*_) {
        if (_.hover != null) {
            let h = move _.hover.?;
            h.~init();
            _.hover = null;
        }
    }

    fn setTheme(*_, kind: ThemeKind, actions: *PaneActionList): void ! RaiiColError {
        const t = TermTheme.forKind(kind);
        _.setCustomTheme(t, kind, actions)?;
    }

    fn setCustomTheme(*_, theme: TermTheme, kind: ThemeKind, actions: *PaneActionList): void ! RaiiColError {
        const scheme_changed = _.theme_kind != kind;
        _.theme = theme;
        _.theme_kind = kind;
        _.term.color_scheme = if (kind == ThemeKind.Dark) ColorScheme.Dark else ColorScheme.Light;
        _.term.palette.applyThemeBase(theme);
        if (_.sync_hold_since_ns == null) {
            _.snap_theme = theme;
            _.snap_palette = _.term.palette;
        }
        if (scheme_changed && _.term.modes.color_scheme_reports) {
            let buf = OwnedBytes.init(_.alloc);
            encodeColorSchemeReport(kind == ThemeKind.Dark, *buf)?;
            actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, buf.asSlice())?)?;
        }
        _.dirty = true;
    }

    fn setMetrics(*_, metrics: CellMetrics, font_size_pt: f32) {
        _.metrics = metrics;
        if (isFiniteF32(font_size_pt) && font_size_pt > 0.0) _.font_size_pt = font_size_pt;
        _.dirty = true;
    }

    fn setOptionAsAlt(*_, mode: OptionAsAlt) { _.option_as_alt = mode; }

    fn setPasswordInput(*_, enabled: bool) {
        _.password_input = enabled;
        if (enabled) _.ime.clear();
        _.dirty = true;
    }

    fn isPasswordInput(): bool { return _.password_input; }
    fn publishedTitle(): []const u8 { return _.published_title.asSlice(); }
    fn publishedCwd(): []const u8 { return _.published_cwd.asSlice(); }
    fn lastTickCompressedPages(): u64 { return _.last_tick_compressed; }
    fn scrollbackStats(): ScrollbackStats { return _.term.primary.stats(); }
    fn compressNow(*_, max_pages: u64): CompressReport { return _.term.primary.compressColdPages(max_pages); }
    fn hasPendingSnapshot(): bool { return _.snap_dirty; }
    fn markPresented(*_) { _.dirty = false; }

    fn restoreMetadata(*_, title: []const u8, cwd: []const u8): void ! RaiiColError {
        * = _.term.history.setTitle(title, true, false)?;
        * = _.term.history.setCwd(cwd)?;
        _.published_title.clearRetainingCapacity();
        _.published_title.appendSlice(title)?;
        _.published_cwd.clearRetainingCapacity();
        _.published_cwd.appendSlice(cwd)?;
    }

    fn clearScrollback(*_) {
        _.term.primary.clearScrollback();
        _.selection = null;
        _.dirty = true;
    }

    fn keyEncodeConfig(): KeyEncodeConfig {
        return KeyEncodeConfig{
            app_cursor: _.term.modes.app_cursor,
            app_keypad: _.term.modes.app_keypad,
            newline_mode: _.term.modes.newline_mode,
            kitty_flags: _.term.kittyFlags(),
            modify_other_keys: _.term.modes.modify_other_keys,
            option_as_alt: _.option_as_alt,
        };
    }

    fn currentPixelSize(): PixelSize {
        const sz = _.term.size();
        const scale: f32 = if (isFiniteF32(_.metrics.scale_factor) && _.metrics.scale_factor > 0.0) _.metrics.scale_factor else 1.0;
        const w_f = (sz.cols as f32) * _.metrics.cell_w * scale;
        const h_f = (sz.rows as f32) * _.metrics.cell_h * scale;
        return PixelSize.init(
            if (isFiniteF32(w_f) && w_f > 0.0) (w_f as u32) else 0,
            if (isFiniteF32(h_f) && h_f > 0.0) (h_f as u32) else 0,
        );
    }

    fn refreshSnapshot(*_): void ! RaiiColError {
        _.term.snapshotInto(*_.snap)?;
        _.snap_palette = _.term.palette;
        _.snap_theme = _.theme;
        _.snap_dirty = false;
        _.dirty = true;
    }

    fn flushSnapshot(*_): void ! RaiiColError {
        if (_.sync_hold_since_ns != null) return;
        if (_.snap_dirty) _.refreshSnapshot()?;
    }

    fn drainVtEvents(*_, actions: *PaneActionList): void ! RaiiColError {
        const sl = _.term.events.asSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            const ev = sl[i];
            const p = ev.payload.asSlice();
            switch (ev.kind) {
                .ReplyBytes => {
                    actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, p)?)?;
                },
                .Bell => { actions.push(PaneAction.simple(_.alloc, PaneActionKind.Bell))?; },
                .TitleChanged => {
                    _.published_title.clearRetainingCapacity();
                    _.published_title.appendSlice(p)?;
                    actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.TitleChanged, p)?)?;
                },
                .CwdChanged => {
                    _.published_cwd.clearRetainingCapacity();
                    _.published_cwd.appendSlice(p)?;
                    actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.CwdChanged, p)?)?;
                },
                .ClipboardCopy => {
                    actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.CopyText, p)?)?;
                },
                .OscExt => {
                    actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.OscExt, p)?)?;
                },
                .TmuxControl => {
                    actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.TmuxControl, p)?)?;
                },
                .PromptMark, .SelectionBgChanged, .SelectionFgChanged => {},
            }
        }
        _.term.events.clear();
    }

    fn feedInner(*_, bytes: []const u8, now_ns: u64, defer_snap: bool, actions: *PaneActionList): void ! RaiiColError {
        if (bytes.len == 0) return;
        const was_sync = _.term.modes.sync_output;
        const may_sync = !was_sync && mayEnableSyncOutput(_.parser, bytes);
        if (may_sync && _.sync_hold_since_ns == null) {
            _.sync_hold_since_ns = now_ns;
        }
        feedVtBytes(*_.term, *_.parser, bytes, now_ns)?;
        _.drainVtEvents(actions)?;
        _.last_activity_ns = now_ns;
        _.compress_pending = true;

        if (_.term.modes.sync_output) {
            if (_.sync_hold_since_ns == null) _.sync_hold_since_ns = now_ns;
            _.snap_dirty = true;
            return;
        }
        _.sync_hold_since_ns = null;
        if (_.term.dirty) {
            _.term.dirty = false;
            if (_.overlay_kind == OverlayKind.Find && !_.find_bar.query.isEmpty()) {
                _.find_dirty = true;
                _.find_dirty_since_ns = now_ns;
            }
            if (defer_snap) {
                _.snap_dirty = true;
            } else {
                _.refreshSnapshot()?;
            }
        }
    }

    /// Feeds incoming PTY bytes and publishes an updated snapshot unless DEC 2026 holds it.
    fn feed(*_, bytes: []const u8, now_ns: u64, actions: *PaneActionList): void ! RaiiColError {
        _.feedInner(bytes, now_ns, false, actions)?;
    }

    /// Feeds incoming PTY bytes while deferring snapshot publication until `flushSnapshot()`.
    fn feedDeferred(*_, bytes: []const u8, now_ns: u64, actions: *PaneActionList): void ! RaiiColError {
        _.feedInner(bytes, now_ns, true, actions)?;
    }

    /// Extracts currently selected plain text, or `null` if no selection is active.
    fn selectedText(*_, alloc: std.mem.Allocator): (OwnedBytes?) ! RaiiColError {
        const sel = _.selection ?? return null;
        return extractSelectionText(alloc, *_.term, sel)?;
    }

    /// Extracts currently selected text as sanitized HTML, or `null` if none / exceeds 64 KiB.
    fn selectedHtml(*_, alloc: std.mem.Allocator): (OwnedBytes?) ! RaiiColError {
        const sel = _.selection ?? return null;
        return extractSelectionHtml(alloc, *_.term, sel, _.term.palette, PUBLISHED_HTML_MAX_BYTES);
    }

    fn viewportAbsRow(*_, vis_row: u64): u64 {
        const sc = _.term.activeScreen();
        return sc.evicted_rows + (sc.viewportAbsIndex(vis_row as usize) as u64);
    }

    fn scrollToAbsRow(*_, target_abs_row: u64): void ! RaiiColError {
        let sc = _.term.activeScreenMut();
        if (target_abs_row < sc.evicted_rows) {
            sc.viewport_offset = sc.scrollbackCount();
        } else {
            const rel = (target_abs_row - sc.evicted_rows) as usize;
            const sb_n = sc.scrollbackCount();
            sc.viewport_offset = if (rel >= sb_n) 0 else (sb_n - rel);
        }
        _.refreshSnapshot()?;
    }

    fn updateHoverAt(*_, vis_row: u64, col: u64): void ! RaiiColError {
        _.clearHover();
        const sc = _.term.activeScreen();
        if ((vis_row as usize) >= sc.rows || (col as usize) >= sc.cols) return;
        const abs_idx = sc.viewportAbsIndex(vis_row as usize);
        const cells = sc.rowCellsAt(abs_idx);
        const ci: usize = col as usize;
        if (ci < cells.len && cells[ci].hyperlink_id != 0) {
            const lid = cells[ci].hyperlink_id;
            if (uri := _.term.hyperlinks.uriFor(lid)) {
                let s_col = ci;
                while (s_col > 0 && _.term.hyperlinks.sameLink(cells[s_col - 1].hyperlink_id, lid)) : (s_col -= 1) {}
                let e_col = ci + 1;
                while (e_col < cells.len && _.term.hyperlinks.sameLink(cells[e_col].hyperlink_id, lid)) : (e_col += 1) {}
                _.hover = HoverLink{
                    row: vis_row,
                    start_col: s_col as u64,
                    end_col: e_col as u64,
                    osc8_id: lid,
                    target: LinkTarget.url(_.alloc, uri)?,
                };
                _.dirty = true;
                return;
            }
        }
        const abs_row = sc.evicted_rows + (abs_idx as u64);
        let lmap = LogicalLineMap.init(_.alloc);
        extractLogicalLine(*_.term, abs_row, *lmap)?;
        let resolved = lmap.resolveHoverAtCell(_.alloc, abs_row, col, _.term.cwd())?;
        if (resolved != null) {
            let h = move resolved.?;
            resolved = null;
            h.row = vis_row;
            _.hover = move h;
            _.dirty = true;
        }
    }

    fn setFindQuery(*_, query: []const u8): void ! RaiiColError {
        _.overlay_kind = OverlayKind.Find;
        _.find_bar.query.clearRetainingCapacity();
        _.find_bar.query.appendSlice(query)?;
        _.find_bar.all_selected = false;
        searchScrollback(_.alloc, *_.term, query, _.find_bar.case_sensitive, *_.find_bar.matches)?;
        _.find_bar.active = 0;
        _.find_dirty = false;
        if (!_.find_bar.matches.isEmpty()) {
            const m = _.find_bar.matches.asSlice()[0];
            _.scrollToAbsRow(m.abs_row)?;
        }
        _.dirty = true;
    }

    fn toggleFindCase(*_): void ! RaiiColError {
        _.find_bar.case_sensitive = !_.find_bar.case_sensitive;
        if (_.overlay_kind == OverlayKind.Find) {
            searchScrollback(_.alloc, *_.term, _.find_bar.query.asSlice(), _.find_bar.case_sensitive, *_.find_bar.matches)?;
            _.find_bar.active = 0;
            _.dirty = true;
        }
    }

    fn findNext(*_, dir: i64): void ! RaiiColError {
        const n = _.find_bar.matches.length();
        if (n == 0) return;
        if (dir >= 0) {
            _.find_bar.active = (_.find_bar.active + 1) % n;
        } else {
            _.find_bar.active = if (_.find_bar.active == 0) (n - 1) else (_.find_bar.active - 1);
        }
        const m = _.find_bar.matches.asSlice()[_.find_bar.active];
        _.scrollToAbsRow(m.abs_row)?;
    }

    fn cancelOverlay(*_) {
        _.overlay_kind = OverlayKind.None;
        _.safe_paste.clear();
        _.dirty = true;
    }

    fn cancelPointer(*_) {
        _.drag = DragState{};
        _.last_edge_scroll_ns = null;
        _.dirty = true;
    }

    fn emitPasteBytes(*_, raw: []const u8, actions: *PaneActionList): void ! RaiiColError {
        const bracketed = _.term.modes.bracketed_paste;
        let trimmed = raw;
        if (!bracketed) {
            while (trimmed.len > 0 && (trimmed[trimmed.len - 1] == 10 || trimmed[trimmed.len - 1] == 13)) {
                trimmed = trimmed[0..trimmed.len - 1];
            }
        }
        if (trimmed.len == 0) return;
        let encoded = OwnedBytes.init(_.alloc);
        encodeBracketedPaste(trimmed, bracketed, *encoded)?;
        actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, encoded.asSlice())?)?;
    }

    fn confirmPaste(*_, actions: *PaneActionList): void ! RaiiColError {
        if (_.overlay_kind != OverlayKind.SafePaste) return;
        let copy_buf = OwnedBytes.fromSlice(_.alloc, _.safe_paste.text.asSlice())?;
        _.overlay_kind = OverlayKind.None;
        _.safe_paste.clear();
        _.emitPasteBytes(copy_buf.asSlice(), actions)?;
        _.dirty = true;
    }

    fn checkSafePasteNeeded(payload: []const u8): bool {
        let lines: u64 = 1;
        let has_ctrl = false;
        let has_end = false;
        let i: usize = 0;
        while (i < payload.len) : (i += 1) {
            const b = payload[i];
            if (b == 10) lines += 1;
            if ((b < 32 && b != 9 && b != 10 && b != 13) || b == 127) has_ctrl = true;
            if (i + 6 <= payload.len && std.mem.eql(u8, payload[i..i + 6], "\x1b[201~")) has_end = true;
        }
        return lines > 1 || has_ctrl || has_end;
    }

    /// Handles one typed `PaneInput` event, emitting resulting outbound `PaneAction`s.
    fn handleInput(*_, input: PaneInput, now_ns: u64, actions: *PaneActionList): void ! RaiiColError {
        _.last_activity_ns = now_ns;
        _.blink_epoch_ns = now_ns;
        _.cursor_blink_on = true;

        switch (input.tag) {
            .Key => {
                if (_.overlay_kind == OverlayKind.SafePaste) {
                    if (input.key_ev.key.kind == KeyKind.Escape) { _.cancelOverlay(); return; }
                    if (input.key_ev.key.kind == KeyKind.Enter) { _.confirmPaste(actions)?; return; }
                    return;
                }
                if (_.overlay_kind == OverlayKind.Find) {
                    if (input.key_ev.key.kind == KeyKind.Escape) { _.cancelOverlay(); return; }
                    if (input.key_ev.key.kind == KeyKind.Enter) {
                        _.findNext(if (input.key_ev.mods.shift) -1 else 1)?;
                        return;
                    }
                    return;
                }
                let out = OwnedBytes.init(_.alloc);
                encodeKeyEvent(input.key_ev, _.keyEncodeConfig(), *out)?;
                if (!out.isEmpty()) {
                    if (_.term.activeScreen().viewport_offset > 0) {
                        _.term.activeScreenMut().viewport_offset = 0;
                        _.refreshSnapshot()?;
                    }
                    actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, out.asSlice())?)?;
                }
            },
            .Commit => {
                const txt = input.text.asSlice();
                _.ime.clear();
                if (txt.len > 0) {
                    actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, txt)?)?;
                }
            },
            .Preedit => {
                if (_.password_input || input.text.isEmpty()) {
                    _.ime.clear();
                } else {
                    _.ime.active = true;
                    _.ime.text.clearRetainingCapacity();
                    _.ime.text.appendSlice(input.text.asSlice())?;
                    _.ime.cursor = input.cursor;
                }
                _.dirty = true;
            },
            .Focus => {
                _.focused = input.focused;
                if (!input.focused) _.ime.clear();
                if (_.term.modes.focus_events) {
                    let out = OwnedBytes.init(_.alloc);
                    encodeFocusEvent(input.focused, *out)?;
                    actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, out.asSlice())?)?;
                }
                _.dirty = true;
            },
            .Copy => {
                let sel_txt = _.selectedText(_.alloc)?;
                if (sel_txt != null) {
                    actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.CopyText, sel_txt.?.asSlice())?)?;
                }
            },
            .Paste => {
                const p = input.text.asSlice();
                if (p.len == 0) {
                    actions.push(PaneAction.simple(_.alloc, PaneActionKind.RequestPaste))?;
                    return;
                }
                if (_.checkSafePasteNeeded(p)) {
                    _.overlay_kind = OverlayKind.SafePaste;
                    _.safe_paste.text.clearRetainingCapacity();
                    _.safe_paste.text.appendSlice(p)?;
                    _.safe_paste.presented = true;
                    _.dirty = true;
                } else {
                    _.emitPasteBytes(p, actions)?;
                }
            },
            .OpenFind => {
                _.overlay_kind = OverlayKind.Find;
                let sel_txt = _.selectedText(_.alloc)?;
                if (sel_txt != null) {
                    const s = sel_txt.?.asSlice();
                    let single_line = s.len > 0 && s.len <= FIND_PREFILL_MAX_BYTES;
                    let k: usize = 0;
                    while (single_line && k < s.len) : (k += 1) {
                        if (s[k] == 10 || s[k] == 13) single_line = false;
                    }
                    if (single_line) {
                        _.setFindQuery(s)?;
                        _.find_bar.all_selected = true;
                    }
                }
                _.dirty = true;
            },
            .CloseOverlay => { _.cancelOverlay(); },
            .JumpPrompt => {
                const cur_top = _.viewportAbsRow(0);
                if (target_row := _.term.history.jumpPrompt(cur_top, input.delta_lines)) {
                    _.scrollToAbsRow(target_row)?;
                }
            },
            .Resize => {
                _.view_width_pt = input.x_pt;
                _.view_h_pt = input.y_pt;
                const next_sz = _.metrics.gridFor(input.x_pt, input.y_pt);
                if (!next_sz.eql(_.term.size())) {
                    _.pending_resize = next_sz;
                    _.pending_resize_at_ns = now_ns;
                }
            },
            .Scroll => {
                const forward_mouse = _.term.modes.mouse_tracking != MouseTrackingMode.Off && !input.mods.shift;
                if (forward_mouse) {
                    const btn = if (input.delta_lines > 0) MouseButton.WheelUp else MouseButton.WheelDown;
                    const steps: u64 = if (input.delta_lines > 0) (input.delta_lines as u64) else ((-input.delta_lines) as u64);
                    const capped = if (steps > 16) 16 else steps;
                    let out = OwnedBytes.init(_.alloc);
                    let s: u64 = 0;
                    while (s < capped) : (s += 1) {
                        * = encodeMouseEvent(MouseEvent{
                            kind: MouseEventKind.Wheel,
                            button: btn,
                            col: input.col,
                            row: input.row,
                            mods: input.mods,
                        }, _.term.modes.mouse_tracking, _.term.modes.mouse_encoding, *out)?;
                    }
                    if (!out.isEmpty()) actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, out.asSlice())?)?;
                } else if (_.term.isAltScreen() && _.term.modes.alt_scroll) {
                    const steps: u64 = if (input.delta_lines > 0) (input.delta_lines as u64) else ((-input.delta_lines) as u64);
                    const capped = if (steps > MAX_ALT_SCROLL_ARROWS) MAX_ALT_SCROLL_ARROWS else steps;
                    const key = if (input.delta_lines > 0) TermKey.named(KeyKind.Up) else TermKey.named(KeyKind.Down);
                    let out = OwnedBytes.init(_.alloc);
                    let s: u64 = 0;
                    while (s < capped) : (s += 1) {
                        encodeKeyEvent(KeyEvent.init(key, KeyMods.none(), KeyAction.Press, &.{}), _.keyEncodeConfig(), *out)?;
                    }
                    if (!out.isEmpty()) actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, out.asSlice())?)?;
                } else {
                    const clamped = if (input.delta_lines > MAX_LOCAL_SCROLL) MAX_LOCAL_SCROLL
                        else if (input.delta_lines < -MAX_LOCAL_SCROLL) -MAX_LOCAL_SCROLL
                        else input.delta_lines;
                    _.term.activeScreenMut().scrollViewport(clamped);
                    _.refreshSnapshot()?;
                }
            },
            .PointerDown => {
                const forward_mouse = _.term.modes.mouse_tracking != MouseTrackingMode.Off && !input.mods.shift;
                if (forward_mouse) {
                    let out = OwnedBytes.init(_.alloc);
                    const ok = encodeMouseEvent(MouseEvent{
                        kind: MouseEventKind.Press,
                        button: input.button,
                        col: input.col,
                        row: input.row,
                        mods: input.mods,
                    }, _.term.modes.mouse_tracking, _.term.modes.mouse_encoding, *out)?;
                    if (ok && !out.isEmpty()) {
                        actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, out.asSlice())?)?;
                    }
                    _.drag = DragState{ kind: DragStateKind.ForwardedMouse, button: input.button };
                    return;
                }
                if (input.button == MouseButton.Left) {
                    // Cmd/Ctrl+Click opens hovered safe link directly.
                    const open_mod = if (_.platform == HostPlatform.MacOs) input.mods.super_key else input.mods.ctrl;
                    if (open_mod) {
                        _.updateHoverAt(input.row, input.col)?;
                        if (_.hover != null) {
                            const safe = if (_.hover.?.target.kind == LinkKind.Url) isSafeUriScheme(_.hover.?.target.uriOrPath()) else true;
                            if (safe) {
                                actions.push(PaneAction.openLink(_.alloc, _.hover.?.target)?)?;
                            }
                            return;
                        }
                    }
                    const pt = AbsPoint.init(_.viewportAbsRow(input.row), input.col);
                    if (input.mods.shift) {
                        if (existing := _.selection) {
                            _.selection = Selection.init(existing.anchor, pt, existing.kind);
                            _.drag = DragState{
                                kind: DragStateKind.LocalSelecting,
                                anchor: existing.anchor,
                                screen: _.term.modes.screen,
                                sel_kind: existing.kind,
                                moved: true,
                            };
                            _.dirty = true;
                            return;
                        }
                    }
                    if (input.clicks == ClickKind.Double) {
                        const wsel = expandWordSelection(*_.term, pt);
                        _.selection = wsel;
                        _.drag = DragState{
                            kind: DragStateKind.LocalSelecting,
                            anchor: wsel.anchor,
                            screen: _.term.modes.screen,
                            sel_kind: SelectionKind.Word,
                            moved: true,
                        };
                    } else if (input.clicks == ClickKind.Triple) {
                        const lsel = expandLineSelection(*_.term, pt);
                        _.selection = lsel;
                        _.drag = DragState{
                            kind: DragStateKind.LocalSelecting,
                            anchor: lsel.anchor,
                            screen: _.term.modes.screen,
                            sel_kind: SelectionKind.Line,
                            moved: true,
                        };
                    } else {
                        const kind = if (input.mods.alt) SelectionKind.Block else SelectionKind.Char;
                        _.selection = null;
                        _.drag = DragState{
                            kind: DragStateKind.LocalSelecting,
                            anchor: pt,
                            screen: _.term.modes.screen,
                            sel_kind: kind,
                            moved: false,
                        };
                    }
                    _.drag_last_x_pt = input.x_pt;
                    _.drag_last_y_pt = input.y_pt;
                    _.dirty = true;
                }
            },
            .PointerMove => {
                _.drag_last_x_pt = input.x_pt;
                _.drag_last_y_pt = input.y_pt;
                if (_.drag.kind == DragStateKind.ForwardedMouse) {
                    let out = OwnedBytes.init(_.alloc);
                    const ok = encodeMouseEvent(MouseEvent{
                        kind: MouseEventKind.Drag,
                        button: _.drag.button,
                        col: input.col,
                        row: input.row,
                        mods: input.mods,
                    }, _.term.modes.mouse_tracking, _.term.modes.mouse_encoding, *out)?;
                    if (ok && !out.isEmpty()) actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, out.asSlice())?)?;
                    return;
                }
                if (_.drag.kind == DragStateKind.LocalSelecting) {
                    const pt = AbsPoint.init(_.viewportAbsRow(input.row), input.col);
                    _.drag.moved = true;
                    _.selection = Selection.init(_.drag.anchor, pt, _.drag.sel_kind);
                    _.dirty = true;
                    return;
                }
                const forward_any = _.term.modes.mouse_tracking == MouseTrackingMode.AnyEvent && !input.mods.shift;
                if (forward_any) {
                    let out = OwnedBytes.init(_.alloc);
                    const ok = encodeMouseEvent(MouseEvent{
                        kind: MouseEventKind.Move,
                        button: MouseButton.None,
                        col: input.col,
                        row: input.row,
                        mods: input.mods,
                    }, _.term.modes.mouse_tracking, _.term.modes.mouse_encoding, *out)?;
                    if (ok && !out.isEmpty()) actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, out.asSlice())?)?;
                }
                const hover_mod = if (_.platform == HostPlatform.MacOs) input.mods.super_key else input.mods.ctrl;
                if (hover_mod) _.updateHoverAt(input.row, input.col)? else _.clearHover();
            },
            .PointerUp => {
                if (_.drag.kind == DragStateKind.ForwardedMouse) {
                    let out = OwnedBytes.init(_.alloc);
                    const ok = encodeMouseEvent(MouseEvent{
                        kind: MouseEventKind.Release,
                        button: input.button,
                        col: input.col,
                        row: input.row,
                        mods: input.mods,
                    }, _.term.modes.mouse_tracking, _.term.modes.mouse_encoding, *out)?;
                    if (ok && !out.isEmpty()) actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, out.asSlice())?)?;
                    _.drag = DragState{};
                    return;
                }
                if (_.drag.kind == DragStateKind.LocalSelecting) {
                    if (_.copy_on_select && _.selection != null) {
                        let sel_txt = _.selectedText(_.alloc)?;
                        if (sel_txt != null) {
                            actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.CopyText, sel_txt.?.asSlice())?)?;
                        }
                    }
                    _.drag = DragState{};
                    _.last_edge_scroll_ns = null;
                }
            },
            .Mouse => {
                let out = OwnedBytes.init(_.alloc);
                const ok = encodeMouseEvent(input.mouse_ev, _.term.modes.mouse_tracking, _.term.modes.mouse_encoding, *out)?;
                if (ok && !out.isEmpty()) actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, out.asSlice())?)?;
            },
        }
    }

    /// Advances all pane timers: DEC 2026 1s safety release, 50ms resize/find debounce,
    /// 530ms cursor blink (stops after 60s idle), drag edge auto-scroll, and 3s idle compression.
    fn tick(*_, now_ns: u64, actions: *PaneActionList): void ! RaiiColError {
        _.last_tick_compressed = 0;

        // 1. DEC 2026 synchronized-output 1 s safety timeout.
        if (since := _.sync_hold_since_ns) {
            if (now_ns >= since && (now_ns - since) >= SYNC_HOLD_MAX_NS) {
                _.term.modes.sync_output = false;
                _.sync_hold_since_ns = null;
                _.refreshSnapshot()?;
            }
        }

        // 2. Debounced resize (50 ms) + ResizePty + CSI 48 in-band resize report.
        if (at := _.pending_resize_at_ns) {
            if (now_ns >= at && (now_ns - at) >= RESIZE_DEBOUNCE_NS) {
                if (next_sz := _.pending_resize) {
                    _.pending_resize = null;
                    _.pending_resize_at_ns = null;
                    _.term.resize(next_sz)?;
                    _.refreshSnapshot()?;
                    const px = _.currentPixelSize();
                    actions.push(PaneAction.resizePty(_.alloc, next_sz, px))?;
                    if (_.term.modes.in_band_resize) {
                        let rep = OwnedBytes.init(_.alloc);
                        encodeInBandResize(next_sz, px, *rep)?;
                        actions.push(PaneAction.withBytes(_.alloc, PaneActionKind.SendBytes, rep.asSlice())?)?;
                    }
                }
            }
        }

        // 3. Debounced Find refresh (50 ms).
        if (_.find_dirty && now_ns >= _.find_dirty_since_ns && (now_ns - _.find_dirty_since_ns) >= FIND_DEBOUNCE_NS) {
            _.find_dirty = false;
            if (_.overlay_kind == OverlayKind.Find && !_.find_bar.query.isEmpty()) {
                searchScrollback(_.alloc, *_.term, _.find_bar.query.asSlice(), _.find_bar.case_sensitive, *_.find_bar.matches)?;
                _.dirty = true;
            }
        }

        // 4. Drag-selection edge auto-scroll (30 pt margin, 50 ms cadence, 1-3 lines).
        if (_.drag.kind == DragStateKind.LocalSelecting && _.drag.moved) {
            let due = true;
            if (prev := _.last_edge_scroll_ns) {
                due = now_ns >= prev && (now_ns - prev) >= EDGE_SCROLL_INTERVAL_NS;
            }
            if (due) {
                let delta: i64 = 0;
                if (_.drag_last_y_pt < EDGE_SCROLL_MARGIN_PT) {
                    const depth = EDGE_SCROLL_MARGIN_PT - _.drag_last_y_pt;
                    const lines: i64 = if (depth > 20.0) (EDGE_SCROLL_MAX_LINES as i64) else if (depth > 10.0) 2 else 1;
                    delta = lines;
                } else if (_.drag_last_y_pt > _.view_h_pt - EDGE_SCROLL_MARGIN_PT) {
                    const depth = _.drag_last_y_pt - (_.view_h_pt - EDGE_SCROLL_MARGIN_PT);
                    const lines: i64 = if (depth > 20.0) (EDGE_SCROLL_MAX_LINES as i64) else if (depth > 10.0) 2 else 1;
                    delta = -lines;
                }
                if (delta != 0) {
                    _.term.activeScreenMut().scrollViewport(delta);
                    _.last_edge_scroll_ns = now_ns;
                    _.refreshSnapshot()?;
                }
            }
        }

        // 5. Cursor blink (530 ms period, stops solid ON after 60 s idle).
        if (_.cursor_blink_enabled && _.focused && _.term.modes.cursor_visible && _.term.activeScreen().cursor_blink) {
            const idle = if (now_ns >= _.last_activity_ns) (now_ns - _.last_activity_ns) else 0;
            if (idle >= BLINK_IDLE_STOP_NS) {
                if (!_.cursor_blink_on) { _.cursor_blink_on = true; _.dirty = true; }
            } else if (now_ns >= _.blink_epoch_ns) {
                const phase = ((now_ns - _.blink_epoch_ns) / BLINK_PERIOD_NS) % 2;
                const want_on = phase == 0;
                if (want_on != _.cursor_blink_on) { _.cursor_blink_on = want_on; _.dirty = true; }
            }
        }

        // 6. Incremental idle scrollback compression (after 3 s idle, 2 pages / 20 ms).
        if (_.compress_pending && now_ns >= _.last_activity_ns && (now_ns - _.last_activity_ns) >= IDLE_COMPRESS_NS) {
            let interval_ok = true;
            if (lc := _.last_compress_ns) {
                interval_ok = now_ns >= lc && (now_ns - lc) >= COMPRESS_INTERVAL_NS;
            }
            if (interval_ok) {
                const rep = _.term.primary.compressColdPages(COMPRESS_BATCH_PAGES);
                _.last_tick_compressed = rep.pages_compressed;
                _.last_compress_ns = now_ns;
                if (rep.pages_compressed == 0) _.compress_pending = false;
            }
        }
    }

    /// Computes the earliest upcoming monotonic nanosecond deadline for event-loop sleep scheduling.
    fn nextTickDeadlineNs(now_ns: u64): u64? {
        let best: u64? = null;
        if (since := _.sync_hold_since_ns) best = minDeadline(best, since +| SYNC_HOLD_MAX_NS);
        if (at := _.pending_resize_at_ns) best = minDeadline(best, at +| RESIZE_DEBOUNCE_NS);
        if (_.find_dirty) best = minDeadline(best, _.find_dirty_since_ns +| FIND_DEBOUNCE_NS);
        if (_.cursor_blink_enabled && _.focused && _.term.modes.cursor_visible) {
            const idle = if (now_ns >= _.last_activity_ns) (now_ns - _.last_activity_ns) else 0;
            if (idle < BLINK_IDLE_STOP_NS && now_ns >= _.blink_epoch_ns) {
                const elapsed = now_ns - _.blink_epoch_ns;
                const next_edge = _.blink_epoch_ns + ((elapsed / BLINK_PERIOD_NS) + 1) * BLINK_PERIOD_NS;
                best = minDeadline(best, next_edge);
            }
        }
        return best;
    }
}

fn minDeadline(cur: u64?, cand: u64): u64 {
    if (v := cur) return if (cand < v) cand else v;
    return cand;
}
