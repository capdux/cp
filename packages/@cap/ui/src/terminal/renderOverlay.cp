// Origin: Ported from _ref/blood/pkg/ui/terminal/render.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Terminal GPU overlay renderer: overlay scrollbar with hover/drag/fade states, bucket-coalesced
// OSC 133 prompt gutter marks & scrollbar ticks, Find search-match scrollbar ticks, frosted Find
// pill, Link preview pill, SafePaste modal confirmation card (regular/compact/tight layouts),
// and accessibility description builders emitting directly into `@cap/ui/src/gpu` `FrameBuffers`.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { decodeUtf8Lossy } from "cap:unicode";
import {
    Color, FACE_MEDIUM, FACE_REGULAR, FACE_SEMIBOLD, FACE_TABULAR_MONO, FrameBuffers, NO_CLIP,
    QUAD_OVERLAY, QUAD_RECT, QUAD_SQUIRCLE, RUN_CLIP_INDEX, RUN_OVERLAY, RUN_TRIM_CAP, Rect, ThemeKind,
    frosted, isFiniteF32, linearToSrgbU8, maxF32, minF32, quad, quadFlagsForBand, textRun,
} from "../gpu/abi.cp";
import { Cut, WidthMethod, fitIntoWith, isHiddenOrControl, scalarWidth, wrapBreak } from "../tokens/types.cp";
import { TermRgb } from "./glyphRaster.cp";
import {
    FindBarState, OverlayHoverTarget, PromptEntry, PromptStatus, RN_MIN_THUMB_H, SafePastePrompt,
    ScrollInfo, ScrollbarVisualState, TermOverlayKind, TermTheme, TerminalRenderGrid, rnClampAlpha,
    rnSafePos, rnViewportAbsRow, srgbAppearance, srgbToUi,
} from "./renderCore.cp";

// --- Overlay & Scrollbar Layout Constants (1:1 Parity with render.blood) ---

pub const SCROLLBAR_WIDTH_PT: f32 = 5.0;
pub const SCROLLBAR_ACTIVE_WIDTH_PT: f32 = 7.0;
pub const SCROLLBAR_INSET_PT: f32 = 3.0;
pub const SCROLLBAR_HIT_WIDTH_PT: f32 = 14.0;
pub const MATCH_TICK_HEIGHT_PT: f32 = 2.0;
pub const ACTIVE_MATCH_TICK_HEIGHT_PT: f32 = 3.0;

pub const PROMPT_MARK_WIDTH_PT: f32 = 3.0;
pub const PROMPT_MARK_GAP_PT: f32 = 3.5;
pub const PROMPT_MARK_MIN_PAD_X_PT: f32 = 7.0;
pub const PROMPT_MARK_MIN_HEIGHT_PT: f32 = 3.0;
pub const PROMPT_MARK_MAX_HEIGHT_PT: f32 = 6.0;
pub const PROMPT_TICK_HEIGHT_PT: f32 = 2.0;

pub const OVERLAY_FROSTED_ALPHA: f32 = 0.88;
pub const OVERLAY_SOLID_ALPHA: f32 = 0.94;
pub const OVERLAY_BORDER_PT: f32 = 0.5;
pub const FIND_PILL_HEIGHT_PT: f32 = 34.0;
pub const FIND_PILL_MARGIN_PT: f32 = 10.0;
pub const FIND_PILL_MIN_WIDTH_PT: f32 = 280.0;
pub const FIND_PILL_MAX_WIDTH_PT: f32 = 400.0;
pub const FIND_RIGHT_PAD: f32 = 6.0;

pub const PASTE_CARD_MAX_WIDTH_PT: f32 = 400.0;
pub const PASTE_CARD_REGULAR_MIN_HEIGHT_PT: f32 = 188.0;
pub const PASTE_GLYPH_WIDTH_EM: f32 = 0.65;
pub const PASTE_LINE_HEIGHT_EM: f32 = 1.25;
pub const PASTE_CARD_TITLE: string = "Confirm paste?";
pub const PASTE_CARD_HINT: string = "Press Enter to paste, Esc to cancel.";
pub const PASTE_HEADER_H: f32 = 20.0;
pub const PASTE_ACTION_H: f32 = 32.0;
pub const PASTE_ACTION_GAP: f32 = 8.0;
pub const PASTE_PREVIEW_LINE_H: f32 = 16.0;
pub const PASTE_MORE_H: f32 = 15.0;

pub const LINK_PREVIEW_FONT_PT: f32 = 11.0;
pub const LINK_PREVIEW_HEIGHT_PT: f32 = 24.0;
pub const LINK_PREVIEW_MARGIN_PT: f32 = 8.0;
pub const LINK_PREVIEW_PADDING_X_PT: f32 = 11.0;
pub const LINK_PREVIEW_MIN_CELLS: u64 = 8;
pub const LINK_PREVIEW_MAX_CELLS: u64 = 96;

pub const OVERLAY_DRAW_BAND: u32 = 6;
pub const SCROLLBAR_DRAW_BAND: u32 = 4;

// --- GPU Helper Primitives for Overlays ---

fn pushOverlayQuad(
    fb: *FrameBuffers, rect: Rect, clip: Rect, clip_ix: u32, band: u32, is_overlay: bool, squircle: bool,
    radius: f32, border_w: f32, fill: Color, border_col: Color, shadow_blur: f32, shadow_dy: f32,
    shadow_alpha: f32, frost_amt: f32
): void ! RaiiColError {
    if (!(rect.w > 0.0 && rect.h > 0.0)) return;
    let flags = quadFlagsForBand(band, is_overlay);
    if (squircle) flags |= QUAD_SQUIRCLE;
    let q = quad(
        rect, clip, QUAD_RECT, flags, radius, border_w,
        fill, border_col, shadow_blur, shadow_dy, shadow_alpha, 1.0,
    );
    if (frost_amt > 0.0) q = frosted(q, frost_amt);
    if (clip_ix != NO_CLIP) q = q.withClipIx(clip_ix);
    fb.quads.push(q)?;
}

fn pushOverlayText(
    fb: *FrameBuffers, rect: Rect, clip: Rect, text: []const u8, size_pt: f32, face: u8, color: Color,
    is_overlay: bool, trim_cap: bool
): void ! RaiiColError {
    if (text.len == 0 || !(rect.w > 0.0 && rect.h > 0.0)) return;
    const off: u32 = fb.text.len as u32;
    fb.text.appendSlice(text)?;
    let align_bits: u8 = 0;
    if (trim_cap) align_bits |= RUN_TRIM_CAP;
    if (is_overlay) align_bits |= RUN_OVERLAY;
    const r = linearToSrgbU8(color.r);
    const g = linearToSrgbU8(color.g);
    const b = linearToSrgbU8(color.b);
    const a: u8 = if (color.a <= 0.0) 0 else if (color.a >= 1.0) 255 else ((color.a * 255.0 + 0.5) as u8);
    fb.runs.push(textRun(rect, clip, off, text.len as u32, size_pt, face, align_bits, r, g, b, a))?;
}

// --- Scrollbar Geometry, OSC 133 Prompt Marks & Search Match Ticks ---

/// Shared overlay-scrollbar track and thumb geometry in pane-local points.
pub struct ScrollbarGeometry {
    track_top: f32 = 0.0,
    track_height: f32 = 0.0,
    thumb_top: f32 = 0.0,
    thumb_height: f32 = 0.0,
    total_rows: u64 = 0,
}

pub fn scrollbarTravel(track_height: f32, thumb_height: f32): f32 {
    return if (track_height > thumb_height) (track_height - thumb_height) else 0.0;
}

pub fn scrollbarGeometry(scroll: ScrollInfo, padding_y: f32, cell_height: f32): ScrollbarGeometry? {
    const scrollback = scroll.scrollback_len;
    const viewport_rows = scroll.viewport_rows;
    if (scrollback == 0 || viewport_rows == 0) return null;
    const total_rows = scrollback +| viewport_rows;
    const total: f64 = total_rows as f64;
    const track_height: f32 = (viewport_rows as f32) * cell_height;
    if (!(total > 0.0)
        || !(track_height > 0.0)
        || !isFiniteF32(track_height)
        || !isFiniteF32(padding_y)
        || !isFiniteF32(padding_y + track_height)) {
        return null;
    }
    const frac_ratio: f32 = @floatCast((viewport_rows as f64) / total);
    const raw_thumb: f32 = track_height * frac_ratio;
    const thumb_height: f32 = if (raw_thumb < RN_MIN_THUMB_H)
        (if (track_height < RN_MIN_THUMB_H) track_height else RN_MIN_THUMB_H)
    else
        raw_thumb;
    const clamped_offset = if (scroll.viewport_offset > scrollback) scrollback else scroll.viewport_offset;
    const pos_frac: f32 = @floatCast(((scrollback - clamped_offset) as f64) / (scrollback as f64));
    const travel = scrollbarTravel(track_height, thumb_height);
    const thumb_top = padding_y + pos_frac * travel;
    if (!isFiniteF32(thumb_top) || !isFiniteF32(thumb_top + thumb_height)) return null;
    return ScrollbarGeometry{
        track_top: padding_y,
        track_height: track_height,
        thumb_top: thumb_top,
        thumb_height: thumb_height,
        total_rows: total_rows,
    };
}

pub fn trackTickOffset(abs_row: u64, total_rows: u64, span: f32): f32 {
    if (total_rows <= 1 || !(span > 0.0) || !isFiniteF32(span)) return 0.0;
    const clamped = if (abs_row >= total_rows) (total_rows - 1) else abs_row;
    const fraction: f32 = @floatCast((clamped as f64) / ((total_rows - 1) as f64));
    return fraction * span;
}

fn promptStatusRank(status: PromptStatus): u8 {
    switch (status) {
        .Pending => return 0,
        .Succeeded => return 1,
        .Failed => return 2,
    }
}

fn promptStatusColor(theme: &TermTheme, status: PromptStatus, alpha_scale: f32): Color {
    switch (status) {
        .Pending => return srgbToUi(theme.fg, 0.22 * alpha_scale),
        .Succeeded => return srgbToUi(theme.ansi[2], 0.32 * alpha_scale),
        .Failed => return srgbToUi(theme.ansi[1], 0.90 * alpha_scale),
    }
}

/// Draws compact rounded OSC 133 prompt marks inside the left padding gutter for visible rows
/// on the primary screen directly into `FrameBuffers.quads`.
pub fn emitPromptGutterMarksToFrame(
    fb: *FrameBuffers, grid: &TerminalRenderGrid, rows: u64, padding_x: f32, padding_y: f32,
    cell_height: f32, clip_rect: Rect, clip_ix: u32
): void ! RaiiColError {
    if (!grid.primary_screen
        || grid.prompts.len == 0
        || rows == 0
        || !isFiniteF32(padding_x)
        || !isFiniteF32(padding_y)
        || !isFiniteF32(cell_height)
        || !(padding_x >= PROMPT_MARK_MIN_PAD_X_PT)
        || !(cell_height >= PROMPT_MARK_MIN_HEIGHT_PT)) {
        return;
    }
    const top_abs = rnViewportAbsRow(grid.scroll, 0);
    const end_abs = top_abs +| rows;
    const prompts = grid.prompts;

    // Binary search first prompt with `abs_row >= top_abs`.
    let lo: usize = 0;
    let hi: usize = prompts.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (prompts[mid].abs_row < top_abs) lo = mid + 1 else hi = mid;
    }
    if (lo >= prompts.len || prompts[lo].abs_row >= end_abs) return;
    const mark_x: f32 = if (padding_x >= 12.0)
        maxF32(2.0, minF32((padding_x - PROMPT_MARK_WIDTH_PT) * 0.5, padding_x - 6.0 - PROMPT_MARK_WIDTH_PT))
    else
        (padding_x - PROMPT_MARK_GAP_PT - PROMPT_MARK_WIDTH_PT);
    const radius = PROMPT_MARK_WIDTH_PT * 0.5;
    let i = lo;
    while (i < prompts.len && prompts[i].abs_row < end_abs) : (i += 1) {
        const entry = prompts[i];
        const row = entry.abs_row - top_abs;
        const mark_h = if (entry.status == PromptStatus.Failed)
            minF32(cell_height, PROMPT_MARK_MAX_HEIGHT_PT)
        else
            PROMPT_MARK_WIDTH_PT;
        const mark_y = padding_y + (row as f32) * cell_height + (cell_height - mark_h) * 0.5;
        if (isFiniteF32(mark_y) && isFiniteF32(mark_y + mark_h)) {
            pushOverlayQuad(
                fb,
                Rect.init(mark_x, mark_y, PROMPT_MARK_WIDTH_PT, mark_h),
                clip_rect, clip_ix, SCROLLBAR_DRAW_BAND, false, false,
                radius, 0.0, promptStatusColor(&grid.theme, entry.status, 1.0),
                Color.clear(), 0.0, 0.0, 0.0, 0.0,
            )?;
        }
    }
}

/// Emits bucket-coalesced OSC 133 prompt ticks along the scrollbar track (`Failed > Succeeded > Pending`).
fn emitPromptScrollbarTicksToFrame(
    fb: *FrameBuffers, prompts: []const PromptEntry, theme: &TermTheme, geometry: ScrollbarGeometry,
    track_x: f32, width: f32, fade_alpha: f32, clip_rect: Rect, clip_ix: u32
): void ! RaiiColError {
    if (prompts.len == 0) return;
    const track_height = geometry.track_height;
    const tick_height = if (track_height < PROMPT_TICK_HEIGHT_PT) track_height else PROMPT_TICK_HEIGHT_PT;
    const tick_span = track_height - tick_height;
    let has_pending = false;
    let pending_bucket: u64 = 0;
    let pending_y: f32 = 0.0;
    let pending_status = PromptStatus.Pending;
    let i: usize = 0;
    while (i < prompts.len) : (i += 1) {
        const entry = prompts[i];
        const y_offset = trackTickOffset(entry.abs_row, geometry.total_rows, tick_span);
        const bucket: u64 = (y_offset / PROMPT_TICK_HEIGHT_PT) as u64;
        if (has_pending && pending_bucket == bucket) {
            if (promptStatusRank(entry.status) > promptStatusRank(pending_status)) {
                pending_status = entry.status;
                pending_y = y_offset;
            }
        } else {
            if (has_pending) {
                pushOverlayQuad(
                    fb,
                    Rect.init(track_x, geometry.track_top + pending_y, width, tick_height),
                    clip_rect, clip_ix, SCROLLBAR_DRAW_BAND, false, false,
                    1.0, 0.0, promptStatusColor(theme, pending_status, fade_alpha),
                    Color.clear(), 0.0, 0.0, 0.0, 0.0,
                )?;
            }
            has_pending = true;
            pending_bucket = bucket;
            pending_y = y_offset;
            pending_status = entry.status;
        }
    }
    if (has_pending) {
        pushOverlayQuad(
            fb,
            Rect.init(track_x, geometry.track_top + pending_y, width, tick_height),
            clip_rect, clip_ix, SCROLLBAR_DRAW_BAND, false, false,
            1.0, 0.0, promptStatusColor(theme, pending_status, fade_alpha),
            Color.clear(), 0.0, 0.0, 0.0, 0.0,
        )?;
    }
}

/// Emits bucket-deduplicated Find search match ticks + active match highlight tick along scrollbar.
fn emitFindMatchTicksToFrame(
    fb: *FrameBuffers, find_bar: FindBarState, theme: &TermTheme, geometry: ScrollbarGeometry, track_x: f32,
    width: f32, clip_rect: Rect, clip_ix: u32
): void ! RaiiColError {
    const track_height = geometry.track_height;
    const tick_height = if (track_height < MATCH_TICK_HEIGHT_PT) track_height else MATCH_TICK_HEIGHT_PT;
    const tick_span = track_height - tick_height;
    const tick_fill = srgbToUi(theme.match_bg, 0.90);
    let has_last = false;
    let last_bucket: u64 = 0;
    let i: usize = 0;
    while (i < find_bar.matches.len) : (i += 1) {
        if (i == find_bar.active) continue;
        const y_offset = trackTickOffset(find_bar.matches[i].abs_row, geometry.total_rows, tick_span);
        const bucket: u64 = (y_offset / MATCH_TICK_HEIGHT_PT) as u64;
        if (has_last && last_bucket == bucket) continue;
        has_last = true;
        last_bucket = bucket;
        pushOverlayQuad(
            fb,
            Rect.init(track_x, geometry.track_top + y_offset, width, tick_height),
            clip_rect, clip_ix, SCROLLBAR_DRAW_BAND, false, false,
            1.0, 0.0, tick_fill, Color.clear(), 0.0, 0.0, 0.0, 0.0,
        )?;
    }
    if (find_bar.active < find_bar.matches.len) {
        const active_h = if (track_height < ACTIVE_MATCH_TICK_HEIGHT_PT) track_height else ACTIVE_MATCH_TICK_HEIGHT_PT;
        const active_y = trackTickOffset(find_bar.matches[find_bar.active].abs_row, geometry.total_rows, track_height - active_h);
        pushOverlayQuad(
            fb,
            Rect.init(track_x, geometry.track_top + active_y, width, active_h),
            clip_rect, clip_ix, SCROLLBAR_DRAW_BAND, false, false,
            1.0, 0.0, srgbToUi(theme.active_match_bg, 1.0), Color.clear(), 0.0, 0.0, 0.0, 0.0,
        )?;
    }
}

/// Draws the overlay scrollbar thumb, hover/drag track, OSC 133 prompt ticks, and Find match ticks.
pub fn emitScrollbarToFrame(
    fb: *FrameBuffers, grid: &TerminalRenderGrid, pane_width: f32, padding_y: f32, cell_height: f32,
    clip_rect: Rect, clip_ix: u32
): void ! RaiiColError {
    const find_open = grid.overlay_kind == TermOverlayKind.Find;
    const dragging = grid.scrollbar_state == ScrollbarVisualState.Dragging;
    const hovered = grid.scrollbar_state == ScrollbarVisualState.Hovered;
    const active = dragging || hovered;
    const fade_alpha: f32 = if (find_open || active)
        1.0
    else if (grid.scrollbar_state == ScrollbarVisualState.Fading)
        rnClampAlpha(grid.scrollbar_fade_alpha, 1.0, 0.0)
    else
        0.0;
    if (!(fade_alpha > 0.0)) return;
    const geometry = scrollbarGeometry(grid.scroll, padding_y, cell_height) ?? return;
    const width = if (active) SCROLLBAR_ACTIVE_WIDTH_PT else SCROLLBAR_WIDTH_PT;
    const radius = width * 0.5;
    const track_x = maxF32(0.0, pane_width - SCROLLBAR_INSET_PT - width);
    const thumb_alpha: f32 = if (dragging) 0.58 else if (hovered) 0.46 else (0.28 * fade_alpha);
    if (active) {
        pushOverlayQuad(
            fb,
            Rect.init(track_x, geometry.track_top, width, geometry.track_height),
            clip_rect, clip_ix, SCROLLBAR_DRAW_BAND, false, false,
            radius, 0.0, srgbToUi(grid.theme.fg, 0.06), Color.clear(), 0.0, 0.0, 0.0, 0.0,
        )?;
    }
    pushOverlayQuad(
        fb,
        Rect.init(track_x, geometry.thumb_top, width, geometry.thumb_height),
        clip_rect, clip_ix, SCROLLBAR_DRAW_BAND, false, false,
        radius, 0.0, srgbToUi(grid.theme.fg, thumb_alpha), Color.clear(), 0.0, 0.0, 0.0, 0.0,
    )?;
    emitPromptScrollbarTicksToFrame(
        fb, grid.prompts, &grid.theme, geometry, track_x, width, fade_alpha, clip_rect, clip_ix,
    )?;
    if (grid.overlay_kind == TermOverlayKind.Find && grid.find_bar.matches.len > 0) {
        emitFindMatchTicksToFrame(fb, grid.find_bar, &grid.theme, geometry, track_x, width, clip_rect, clip_ix)?;
    }
}

// --- Frosted Surface Styling, Perceptual Dimming, & Link Preview ---

pub enum FrostMode: u8 {
    Frosted = 0,
    Solid = 1,
}

pub fn paneFrost(focused: bool): FrostMode { return if (focused) FrostMode.Frosted else FrostMode.Solid; }

/// Converts a perceived dim strength into the linear-light veil alpha matching dark/light grounds.
pub fn perceptualDimAlpha(alpha: f32, appearance: ThemeKind): f32 {
    const strength = rnClampAlpha(alpha, 1.0, 0.0);
    if (appearance == ThemeKind.Dark) return 1.0 - std.math.pow(f32, 1.0 - strength, 2.2);
    return std.math.pow(f32, strength, 1.35);
}

pub fn overlayPanelFill(ground: TermRgb, appearance: ThemeKind, alpha: f32): Color {
    const tint = srgbToUi(ground, 1.0);
    const panel = if (appearance == ThemeKind.Dark)
        Color.overSrgb(tint, Color.fromRgb(0xFFFFFF, 1.0), 0.045)
    else
        Color.overSrgb(tint, Color.fromRgb(0xFFFFFF, 1.0), 0.85);
    return panel.withAlpha(alpha);
}

pub fn overlayBorderColor(appearance: ThemeKind): Color {
    return if (appearance == ThemeKind.Dark)
        Color.fromRgb(0xFFFFFF, 0.055)
    else
        Color.fromRgb(0x000000, 0.20);
}

pub fn overlayInk(theme: &TermTheme, strength: f32): Color {
    return Color.overSrgb(srgbToUi(theme.bg, 1.0), srgbToUi(theme.fg, 1.0), strength);
}

/// Computes cell budget for the 11 pt mono link-preview pill.
pub fn linkPreviewMaxCells(grid_width: f32, cell_width: f32, font_size_pt: f32): u64 {
    const preview_cell_w = cell_width * (LINK_PREVIEW_FONT_PT / font_size_pt);
    const chrome_w = (LINK_PREVIEW_MARGIN_PT + LINK_PREVIEW_PADDING_X_PT + OVERLAY_BORDER_PT) * 2.0;
    const avail_w = grid_width - chrome_w;
    if (!isFiniteF32(preview_cell_w) || !isFiniteF32(avail_w) || !(preview_cell_w > 0.0) || !(avail_w > 0.0)) {
        return 0;
    }
    const ratio = avail_w / preview_cell_w;
    if (!isFiniteF32(ratio)) return 0;
    if (ratio >= (LINK_PREVIEW_MAX_CELLS as f32)) return LINK_PREVIEW_MAX_CELLS;
    const cells: u64 = ratio as u64;
    return if (cells < LINK_PREVIEW_MIN_CELLS) 0 else cells;
}

/// Formats and middle-truncates a hovered link URL to fit `max_cells`.
pub fn formatLinkPreview(
    alloc: std.mem.Allocator, target: []const u8, max_cells: u64, method: WidthMethod
): OwnedBytes ! RaiiColError {
    let clean = OwnedBytes.init(alloc);
    if (max_cells == 0 || target.len == 0) return clean;
    // Strip ASCII control bytes before fitting.
    let i: usize = 0;
    while (i < target.len) : (i += 1) {
        const b = target[i];
        if (b >= 0x20 && b != 0x7F) clean.appendByte(b)?;
    }
    let out = OwnedBytes.init(alloc);
    fitIntoWith(clean.asSlice(), max_cells, Cut.Middle, method, *out)?;
    return out;
}

/// Emits the non-interactive hovered link preview capsule into `FrameBuffers`.
pub fn emitLinkPreviewToFrame(
    fb: *FrameBuffers, grid: &TerminalRenderGrid, label: []const u8, at_top: bool, pane_width: f32,
    pane_height: f32, clip_rect: Rect, clip_ix: u32
): void ! RaiiColError {
    if (label.len == 0) return;
    const appearance = srgbAppearance(grid.theme.bg);
    const frost = paneFrost(grid.focused);
    const pill_w = minF32(
        maxF32(64.0, (label.len as f32) * (LINK_PREVIEW_FONT_PT * 0.62) + LINK_PREVIEW_PADDING_X_PT * 2.0),
        maxF32(0.0, pane_width - LINK_PREVIEW_MARGIN_PT * 2.0),
    );
    const pill_y = if (at_top)
        LINK_PREVIEW_MARGIN_PT
    else
        maxF32(LINK_PREVIEW_MARGIN_PT, pane_height - LINK_PREVIEW_MARGIN_PT - LINK_PREVIEW_HEIGHT_PT);
    const pill_rect = Rect.init(LINK_PREVIEW_MARGIN_PT, pill_y, pill_w, LINK_PREVIEW_HEIGHT_PT);
    const fill_alpha = if (frost == FrostMode.Frosted) OVERLAY_FROSTED_ALPHA else OVERLAY_SOLID_ALPHA;
    pushOverlayQuad(
        fb, pill_rect, clip_rect, clip_ix, OVERLAY_DRAW_BAND, true, false,
        LINK_PREVIEW_HEIGHT_PT * 0.5, OVERLAY_BORDER_PT,
        overlayPanelFill(grid.theme.bg, appearance, fill_alpha),
        overlayBorderColor(appearance),
        24.0, 8.0, if (appearance == ThemeKind.Dark) 0.48 else 0.20,
        if (frost == FrostMode.Frosted) 1.0 else 0.0,
    )?;
    const text_rect = Rect.init(
        pill_rect.x + LINK_PREVIEW_PADDING_X_PT,
        pill_rect.y,
        maxF32(0.0, pill_rect.w - LINK_PREVIEW_PADDING_X_PT * 2.0),
        pill_rect.h,
    );
    pushOverlayText(
        fb, text_rect, pill_rect, label, LINK_PREVIEW_FONT_PT,
        grid.mono_face, srgbToUi(grid.theme.fg, 0.88), true, true,
    )?;
}

// --- Find Pill Layout & GPU Emission ---

pub struct FindPillLayout {
    pill: Rect = Rect.zero(),
    show_controls: bool = false,
    case_btn: Rect = Rect.zero(),
    prev_btn: Rect = Rect.zero(),
    next_btn: Rect = Rect.zero(),
    close_btn: Rect = Rect.zero(),
}

pub fn findPillLayout(pane_width: f32, query_len: usize): FindPillLayout {
    const avail = maxF32(0.0, pane_width - FIND_PILL_MARGIN_PT * 2.0);
    const extra: f32 = if (query_len > 12) (((query_len - 12) as f32) * 7.5) else 0.0;
    const width = minF32(avail, minF32(FIND_PILL_MAX_WIDTH_PT, FIND_PILL_MIN_WIDTH_PT + extra));
    const pill = Rect.init(pane_width - FIND_PILL_MARGIN_PT - width, FIND_PILL_MARGIN_PT, width, FIND_PILL_HEIGHT_PT);
    const y = pill.y + (pill.h - 22.0) * 0.5;
    const close_btn = Rect.init(pill.right() - FIND_RIGHT_PAD - 22.0, y, 22.0, 22.0);
    const next_btn = close_btn.offset(-24.0, 0.0);
    const prev_btn = next_btn.offset(-23.0, 0.0);
    const case_btn = Rect.init(prev_btn.x - 26.0, y, 24.0, 22.0);
    return FindPillLayout{
        pill: pill,
        show_controls: width >= 220.0,
        case_btn: case_btn,
        prev_btn: prev_btn,
        next_btn: next_btn,
        close_btn: close_btn,
    };
}

pub fn formatFindCounter(alloc: std.mem.Allocator, fb_state: FindBarState): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    if (fb_state.query.len == 0) return out;
    if (fb_state.matches.len == 0) {
        out.appendSlice("0/0")?;
        return out;
    }
    out.appendFmt("{}/{}", .{ fb_state.active + 1, fb_state.matches.len })?;
    return out;
}

fn emitFindButtonToFrame(
    fb: *FrameBuffers, grid: &TerminalRenderGrid, find_bar: FindBarState, target: OverlayHoverTarget,
    rect: Rect, clip_rect: Rect, clip_ix: u32
): void ! RaiiColError {
    const appearance = srgbAppearance(grid.theme.bg);
    const dark = appearance == ThemeKind.Dark;
    const active = target == OverlayHoverTarget.FindCase && find_bar.case_sensitive;
    const disabled = (target == OverlayHoverTarget.FindPrev || target == OverlayHoverTarget.FindNext)
        && find_bar.matches.len == 0;
    let ink = overlayInk(&grid.theme, 0.72);
    let bg = Color.clear();
    let border_w: f32 = 0.0;
    let border_col = Color.clear();
    if (active) {
        const panel = overlayPanelFill(grid.theme.bg, appearance, 1.0);
        bg = if (dark)
            Color.overSrgb(panel, Color.fromRgb(0xCB4050, 1.0), 0.28)
        else
            Color.overSrgb(panel, Color.fromRgb(0xC42B3E, 1.0), 0.14);
        border_w = 0.5;
        border_col = if (dark) Color.fromRgb(0xF0525F, 0.45) else Color.fromRgb(0xC41E3A, 0.35);
        ink = Color.fromRgb(if (dark) 0xE6E7EB else 0xC41E3A, 1.0);
    } else if (disabled) {
        ink = ink.withAlpha(0.38);
    } else if (grid.overlay_hover == target) {
        bg = if (dark) Color.fromRgb(0xFFFFFF, 0.04) else Color.fromRgb(0x000000, 0.08);
    }
    if (bg.a > 0.0 || border_w > 0.0) {
        pushOverlayQuad(
            fb, rect, clip_rect, clip_ix, OVERLAY_DRAW_BAND, true, true,
            6.0, border_w, bg, border_col, 0.0, 0.0, 0.0, 0.0,
        )?;
    }
    const label: string = switch (target) {
        .FindCase => "Aa",
        .FindPrev => "^",
        .FindNext => "v",
        .FindClose => "x",
        else => "",
    };
    if (label.len > 0) {
        const face: u8 = if (active) FACE_SEMIBOLD else FACE_MEDIUM;
        pushOverlayText(fb, rect, clip_rect, label, 11.5, face, ink, true, true)?;
    }
}

/// Emits the frosted top-right Find pill, query text, match counter, and action buttons.
pub fn emitFindPillToFrame(
    alloc: std.mem.Allocator, fb: *FrameBuffers, grid: &TerminalRenderGrid, pane_width: f32, clip_rect: Rect,
    clip_ix: u32
): void ! RaiiColError {
    const find_bar = grid.find_bar;
    const layout = findPillLayout(pane_width, find_bar.query.len);
    if (!(layout.pill.w > 0.0 && layout.pill.h > 0.0)) return;
    const appearance = srgbAppearance(grid.theme.bg);
    const dark = appearance == ThemeKind.Dark;
    const frost = paneFrost(grid.focused);
    const fill_alpha = if (frost == FrostMode.Frosted) OVERLAY_FROSTED_ALPHA else OVERLAY_SOLID_ALPHA;
    pushOverlayQuad(
        fb, layout.pill, clip_rect, clip_ix, OVERLAY_DRAW_BAND, true, true,
        11.0, OVERLAY_BORDER_PT,
        overlayPanelFill(grid.theme.bg, appearance, fill_alpha),
        overlayBorderColor(appearance),
        24.0, 8.0, if (dark) 0.48 else 0.20,
        if (frost == FrostMode.Frosted) 1.0 else 0.0,
    )?;
    const quiet_ink = overlayInk(&grid.theme, 0.72);
    const query_x = layout.pill.x + 28.0;
    const right_edge = if (layout.show_controls) (layout.case_btn.x - 42.0) else (layout.pill.right() - 40.0);
    const query_w = maxF32(0.0, right_edge - query_x);
    const query_rect = Rect.init(query_x, layout.pill.y, query_w, layout.pill.h);
    if (find_bar.query.len == 0) {
        if (grid.focused && !find_bar.all_selected) {
            pushOverlayQuad(
                fb, Rect.init(query_x, layout.pill.y + (layout.pill.h - 15.0) * 0.5, 1.5, 15.0),
                layout.pill, clip_ix, OVERLAY_DRAW_BAND, true, false,
                0.75, 0.0, srgbToUi(grid.theme.cursor, 1.0), Color.clear(), 0.0, 0.0, 0.0, 0.0,
            )?;
        }
        pushOverlayText(
            fb, query_rect.offset(4.0, 0.0), layout.pill, "Find...",
            13.0, FACE_REGULAR, overlayInk(&grid.theme, 0.58), true, true,
        )?;
    } else {
        if (find_bar.all_selected) {
            const chip_fill = Color.overSrgb(
                srgbToUi(grid.theme.bg, 1.0),
                srgbToUi(grid.theme.selection_bg, 1.0),
                rnClampAlpha(grid.theme.selection_alpha, 1.0, 0.34),
            );
            pushOverlayQuad(
                fb, Rect.init(query_x, layout.pill.y + 6.0, minF32(query_w, (find_bar.query.len as f32) * 8.0 + 8.0), 22.0),
                layout.pill, clip_ix, OVERLAY_DRAW_BAND, true, false,
                5.0, 0.0, chip_fill, Color.clear(), 0.0, 0.0, 0.0, 0.0,
            )?;
        }
        pushOverlayText(
            fb, query_rect, layout.pill, find_bar.query,
            13.0, FACE_REGULAR, srgbToUi(grid.theme.fg, 1.0), true, true,
        )?;
        if (grid.focused && !find_bar.all_selected) {
            const caret_x = minF32(query_rect.right(), query_x + (find_bar.query.len as f32) * 7.8 + 2.0);
            pushOverlayQuad(
                fb, Rect.init(caret_x, layout.pill.y + (layout.pill.h - 15.0) * 0.5, 1.5, 15.0),
                layout.pill, clip_ix, OVERLAY_DRAW_BAND, true, false,
                0.75, 0.0, srgbToUi(grid.theme.cursor, 1.0), Color.clear(), 0.0, 0.0, 0.0, 0.0,
            )?;
        }
    }
    const counter = formatFindCounter(alloc, find_bar)?;
    if (counter.len > 0) {
        const missed = find_bar.matches.len == 0;
        const cnt_ink = if (missed) Color.fromRgb(if (dark) 0xFFA4AC else 0x8A2433, 1.0) else quiet_ink;
        const cnt_rect = Rect.init(right_edge + 4.0, layout.pill.y, 34.0, layout.pill.h);
        pushOverlayText(fb, cnt_rect, layout.pill, counter.asSlice(), 11.0, FACE_TABULAR_MONO, cnt_ink, true, true)?;
    }
    if (layout.show_controls) {
        pushOverlayQuad(
            fb, Rect.init(layout.case_btn.x - 5.0, layout.pill.y + (layout.pill.h - 14.0) * 0.5, 0.5, 14.0),
            layout.pill, clip_ix, OVERLAY_DRAW_BAND, true, false,
            0.0, 0.0,
            if (dark) Color.fromRgb(0xFFFFFF, 0.018) else Color.fromRgb(0x000000, 0.12),
            Color.clear(), 0.0, 0.0, 0.0, 0.0,
        )?;
        emitFindButtonToFrame(fb, grid, find_bar, OverlayHoverTarget.FindCase, layout.case_btn, layout.pill, clip_ix)?;
        emitFindButtonToFrame(fb, grid, find_bar, OverlayHoverTarget.FindPrev, layout.prev_btn, layout.pill, clip_ix)?;
        emitFindButtonToFrame(fb, grid, find_bar, OverlayHoverTarget.FindNext, layout.next_btn, layout.pill, clip_ix)?;
        emitFindButtonToFrame(fb, grid, find_bar, OverlayHoverTarget.FindClose, layout.close_btn, layout.pill, clip_ix)?;
    }
}

// --- SafePaste Card Layout, Preview Sanitization & GPU Emission ---

pub struct PasteCardSpec {
    margin: f32 = 12.0,
    padding_x: f32 = 20.0,
    padding_y: f32 = 18.0,
    gap: f32 = 10.0,
    radius: f32 = 18.0,
    well_padding_x: f32 = 11.0,
    well_padding_y: f32 = 8.0,
    well_radius: f32 = 8.0,
    title_size: f32 = 15.0,
    body_size: f32 = 12.5,
}

pub const PASTE_CARD_REGULAR: PasteCardSpec = PasteCardSpec{
    margin: 12.0, padding_x: 20.0, padding_y: 18.0, gap: 10.0, radius: 18.0,
    well_padding_x: 11.0, well_padding_y: 8.0, well_radius: 8.0, title_size: 15.0, body_size: 12.5,
};

pub const PASTE_CARD_COMPACT: PasteCardSpec = PasteCardSpec{
    margin: 2.0, padding_x: 10.0, padding_y: 3.0, gap: 1.0, radius: 14.0,
    well_padding_x: 6.0, well_padding_y: 1.0, well_radius: 5.0, title_size: 13.0, body_size: 11.0,
};

pub const PASTE_CARD_TIGHT: PasteCardSpec = PasteCardSpec{
    margin: 2.0, padding_x: 6.0, padding_y: 2.0, gap: 1.0, radius: 10.0,
    well_padding_x: 4.0, well_padding_y: 1.0, well_radius: 4.0, title_size: 11.0, body_size: 9.0,
};

pub struct PastePreview {
    starts: [4]usize = [0, 0, 0, 0],
    ends: [4]usize = [0, 0, 0, 0],
    shown: usize = 0,
    more: bool = false,
}

struct LineSplit {
    end: usize = 0,
    next: usize = 0,
}

fn nextLineBreak(text: []const u8, start: usize, limit: usize): LineSplit {
    let i = start;
    while (i < limit) : (i += 1) {
        if (text[i] == '\n') return LineSplit{ end: i, next: i + 1 };
        if (text[i] == '\r') {
            const next = if (i + 1 < limit && text[i + 1] == '\n') (i + 2) else (i + 1);
            return LineSplit{ end: i, next: next };
        }
    }
    return LineSplit{ end: limit, next: limit + 1 };
}

pub fn pastePreview(prompt: SafePastePrompt, hidden: bool): PastePreview {
    if (hidden) return PastePreview{ shown: 1 };
    let preview = PastePreview{};
    const limit = if (prompt.text.len > 2048) 2048 else prompt.text.len;
    let start: usize = 0;
    while (preview.shown < 4 && start <= limit) {
        const sp = nextLineBreak(prompt.text, start, limit);
        preview.starts[preview.shown] = start;
        preview.ends[preview.shown] = sp.end;
        preview.shown += 1;
        start = sp.next;
    }
    preview.more = prompt.line_count > (preview.shown as u64) || start < prompt.text.len || limit < prompt.text.len;
    return preview;
}

pub fn pastePreviewLine(alloc: std.mem.Allocator, text: []const u8): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let at: usize = 0;
    let visible: u64 = 0;
    while (at < text.len) {
        if (visible >= 50) {
            out.appendSlice("...")?;
            break;
        }
        const st = decodeUtf8Lossy(text, at);
        const step: usize = if (st.len > 0) (st.len as usize) else 1;
        const cp = st.codepoint;
        if (cp == 0x1B) { out.appendSlice("^]")?; }
        else if (cp == 0x0D) { out.appendSlice("\\r")?; }
        else if (cp == 0x09) { out.appendSlice("\\t")?; }
        else if (cp == 0x00) { out.appendSlice("\\0")?; }
        else if (cp == 0x7F) { out.appendSlice("^?")?; }
        else if (isHiddenOrControl(cp)) {
            const before = out.len;
            out.appendFmt("\\u{{{X:0>4}}}", .{ cp })?;
            visible += ((out.len - before) as u64) -| 1;
        } else {
            const end = if (at + step <= text.len) (at + step) else text.len;
            out.appendSlice(text[at..end])?;
            if (scalarWidth(cp) > 1) visible += 1;
        }
        at += step;
        visible += 1;
    }
    return out;
}

pub fn formatPasteDetail(alloc: std.mem.Allocator, prompt: SafePastePrompt): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    out.reserve(96)?;
    out.appendFmt("This paste contains {}", .{ prompt.line_count })?;
    if (prompt.line_count == 1) {
        out.appendSlice(" line")?;
    } else { out.appendSlice(" lines")?; }
    if (prompt.has_control) out.appendSlice(", control bytes")?;
    if (prompt.has_bracket_end) out.appendSlice(", and a bracketed-paste end sequence")?;
    out.appendSlice(".")?;
    return out;
}

fn pasteTextLines(text: []const u8, size: f32, width: f32): u64 {
    const columns: u64 = maxF32(1.0, width / (size * PASTE_GLYPH_WIDTH_EM)) as u64;
    let lines: u64 = 0;
    let at: usize = 0;
    while (at < text.len) {
        const brk = wrapBreak(text, at, text.len, columns);
        at = if (brk.next > at) brk.next else (at + 1);
        lines += 1;
    }
    return if (lines == 0) 1 else lines;
}

pub fn pasteCardFits(spec: PasteCardSpec, detail: []const u8, pane_width: f32, pane_height: f32): bool {
    const card_w = minF32(PASTE_CARD_MAX_WIDTH_PT, pane_width - spec.margin * 2.0);
    const inner_w = card_w - spec.padding_x * 2.0;
    const well_w = inner_w - spec.well_padding_x * 2.0;
    if (!(well_w >= spec.body_size * PASTE_GLYPH_WIDTH_EM)) return false;
    const title_lines = pasteTextLines(PASTE_CARD_TITLE, spec.title_size, inner_w);
    const body_lines = pasteTextLines(detail, spec.body_size, well_w)
        + pasteTextLines(PASTE_CARD_HINT, spec.body_size, inner_w);
    const text_sz = (title_lines as f32) * spec.title_size + (body_lines as f32) * spec.body_size;
    const spacing = (spec.margin + spec.padding_y + spec.gap + spec.well_padding_y) * 2.0;
    return text_sz * PASTE_LINE_HEIGHT_EM + spacing <= pane_height;
}

pub struct PasteCardLayout {
    spec: PasteCardSpec = PASTE_CARD_REGULAR,
    detail_h: f32 = 0.0,
    preview: PastePreview = PastePreview{},
    preview_h: f32 = 0.0,
    card: Rect = Rect.zero(),
    show_buttons: bool = false,
    cancel_btn: Rect = Rect.zero(),
    confirm_btn: Rect = Rect.zero(),
}

pub fn computePasteCardLayout(
    prompt: SafePastePrompt, detail: []const u8, password_hidden: bool, pane_width: f32, pane_height: f32
): PasteCardLayout {
    const spec = PASTE_CARD_REGULAR;
    const width = minF32(PASTE_CARD_MAX_WIDTH_PT, pane_width - spec.margin * 2.0);
    const inner = width - spec.padding_x * 2.0;
    const room = pane_height - spec.margin * 2.0;
    if (pane_height >= PASTE_CARD_REGULAR_MIN_HEIGHT_PT && inner >= 176.0) {
        const detail_h: f32 = (pasteTextLines(detail, spec.body_size, inner) as f32) * 17.0;
        let height = (spec.padding_y + spec.gap) * 2.0 + PASTE_HEADER_H + detail_h + PASTE_ACTION_H;
        if (height <= room) {
            const preview = pastePreview(prompt, password_hidden);
            let preview_h = spec.well_padding_y * 2.0 + (preview.shown as f32) * PASTE_PREVIEW_LINE_H;
            if (preview.more) preview_h += PASTE_MORE_H;
            if (height + spec.gap + preview_h <= room) {
                height += spec.gap + preview_h;
            } else { preview_h = 0.0; }
            const card = Rect.init((pane_width - width) * 0.5, (pane_height - height) * 0.5, width, height);
            const btn_w = (inner - PASTE_ACTION_GAP) * 0.5;
            const cancel_btn = Rect.init(
                card.x + spec.padding_x,
                card.bottom() - spec.padding_y - PASTE_ACTION_H,
                btn_w,
                PASTE_ACTION_H,
            );
            return PasteCardLayout{
                spec: spec,
                detail_h: detail_h,
                preview: preview,
                preview_h: preview_h,
                card: card,
                show_buttons: true,
                cancel_btn: cancel_btn,
                confirm_btn: cancel_btn.offset(btn_w + PASTE_ACTION_GAP, 0.0),
            };
        }
    }
    const fallback = if (pasteCardFits(PASTE_CARD_COMPACT, detail, pane_width, pane_height))
        PASTE_CARD_COMPACT
    else
        PASTE_CARD_TIGHT;
    const cw = minF32(PASTE_CARD_MAX_WIDTH_PT, maxF32(0.0, pane_width - fallback.margin * 2.0));
    const ch = minF32(maxF32(48.0, pane_height - fallback.margin * 2.0), 120.0);
    return PasteCardLayout{
        spec: fallback,
        card: Rect.init((pane_width - cw) * 0.5, (pane_height - ch) * 0.5, cw, ch),
        show_buttons: false,
    };
}

/// Emits the SafePaste modal backdrop, frosted card, preview well, and Cancel/Paste actions.
pub fn emitSafePasteToFrame(
    alloc: std.mem.Allocator, fb: *FrameBuffers, grid: &TerminalRenderGrid, pane_width: f32,
    pane_height: f32, clip_rect: Rect, clip_ix: u32
): void ! RaiiColError {
    const prompt = grid.safe_paste;
    const detail = formatPasteDetail(alloc, prompt)?;
    const appearance = srgbAppearance(grid.theme.bg);
    const dark = appearance == ThemeKind.Dark;
    const layout = computePasteCardLayout(prompt, detail.asSlice(), grid.password_input, pane_width, pane_height);
    const spec = layout.spec;

    // 1. Full-pane dim backdrop.
    pushOverlayQuad(
        fb, Rect.init(0.0, 0.0, pane_width, pane_height), clip_rect, clip_ix,
        OVERLAY_DRAW_BAND, true, false, 0.0, 0.0,
        Color.srgb(0, 0, 0, perceptualDimAlpha(0.40, appearance)),
        Color.clear(), 0.0, 0.0, 0.0, 0.0,
    )?;

    // 2. Modal card surface.
    const frost = paneFrost(grid.focused);
    const fill_alpha = if (frost == FrostMode.Frosted) OVERLAY_FROSTED_ALPHA else OVERLAY_SOLID_ALPHA;
    pushOverlayQuad(
        fb, layout.card, clip_rect, clip_ix, OVERLAY_DRAW_BAND, true, true,
        spec.radius, OVERLAY_BORDER_PT,
        overlayPanelFill(grid.theme.bg, appearance, fill_alpha),
        overlayBorderColor(appearance),
        56.0, 20.0, if (dark) 0.58 else 0.24,
        if (frost == FrostMode.Frosted) 1.0 else 0.0,
    )?;
    const inner_x = layout.card.x + spec.padding_x;
    const inner_w = maxF32(0.0, layout.card.w - spec.padding_x * 2.0);
    let cursor_y = layout.card.y + spec.padding_y;
    pushOverlayText(
        fb, Rect.init(inner_x, cursor_y, inner_w, PASTE_HEADER_H), layout.card,
        PASTE_CARD_TITLE, spec.title_size, FACE_SEMIBOLD,
        srgbToUi(grid.theme.fg, 1.0), true, true,
    )?;
    cursor_y += PASTE_HEADER_H + spec.gap;
    const risky = prompt.has_control || prompt.has_bracket_end;
    const quiet = overlayInk(&grid.theme, 0.72);
    const detail_ink = if (risky) Color.fromRgb(if (dark) 0xFFCF7E else 0x804807, 1.0) else quiet;
    const detail_h = if (layout.detail_h > 0.0) layout.detail_h else 18.0;
    pushOverlayText(
        fb, Rect.init(inner_x, cursor_y, inner_w, detail_h), layout.card,
        detail.asSlice(), spec.body_size, FACE_REGULAR, detail_ink, true, false,
    )?;
    cursor_y += detail_h + spec.gap;
    const panel = overlayPanelFill(grid.theme.bg, appearance, 1.0);
    if (layout.show_buttons) {
        if (layout.preview_h > 0.0) {
            const well_rect = Rect.init(inner_x, cursor_y, inner_w, layout.preview_h);
            const black = Color.fromRgb(0x000000, 1.0);
            const well_fill = if (dark)
                Color.overSrgb(panel, black, 0.26)
            else
                Color.overSrgb(Color.fromRgb(0xFFFFFF, 1.0), black, 0.05);
            const well_border = if (dark) Color.fromRgb(0xFFFFFF, 0.016) else black.withAlpha(0.10);
            pushOverlayQuad(
                fb, well_rect, layout.card, clip_ix, OVERLAY_DRAW_BAND, true, true,
                spec.well_radius, 0.5, well_fill, well_border, 0.0, 0.0, 0.0, 0.0,
            )?;
            let line_y = well_rect.y + spec.well_padding_y;
            let li: usize = 0;
            while (li < layout.preview.shown) : (li += 1) {
                if (grid.password_input) {
                    pushOverlayText(
                        fb, Rect.init(well_rect.x + spec.well_padding_x, line_y, maxF32(0.0, well_rect.w - spec.well_padding_x * 2.0), PASTE_PREVIEW_LINE_H),
                        well_rect, "Preview hidden during password entry.",
                        11.5, grid.mono_face, quiet, true, true,
                    )?;
                } else {
                    const s_idx = layout.preview.starts[li];
                    const e_idx = layout.preview.ends[li];
                    const raw_line = if (e_idx <= prompt.text.len && s_idx <= e_idx) prompt.text[s_idx..e_idx] else &.{};
                    const clean_line = pastePreviewLine(alloc, raw_line)?;
                    pushOverlayText(
                        fb, Rect.init(well_rect.x + spec.well_padding_x, line_y, maxF32(0.0, well_rect.w - spec.well_padding_x * 2.0), PASTE_PREVIEW_LINE_H),
                        well_rect, clean_line.asSlice(),
                        11.5, grid.mono_face, srgbToUi(grid.theme.fg, 1.0), true, true,
                    )?;
                }
                line_y += PASTE_PREVIEW_LINE_H;
            }
        }

        // Cancel & Paste action buttons.
        const white = Color.fromRgb(0xFFFFFF, 1.0);
        const black = Color.fromRgb(0x000000, 1.0);
        const primary = Color.fromRgb(if (dark) 0xE6E7EB else 0x1D1D1F, 1.0);
        const hovering_cancel = grid.overlay_hover == OverlayHoverTarget.PasteCancel;
        const cancel_fill = if (dark)
            Color.overSrgb(panel, white, if (hovering_cancel) 0.13 else 0.09)
        else
            Color.overSrgb(panel, black, if (hovering_cancel) 0.09 else 0.055);
        const cancel_edge = if (dark) white.withAlpha(0.025) else black.withAlpha(0.12);
        pushOverlayQuad(
            fb, layout.cancel_btn, layout.card, clip_ix, OVERLAY_DRAW_BAND, true, true,
            9.0, 0.5, cancel_fill, cancel_edge, 0.0, 0.0, 0.0, 0.0,
        )?;
        pushOverlayText(fb, layout.cancel_btn, layout.card, "Cancel", 13.0, FACE_MEDIUM, primary, true, true)?;
        let confirm_fill = if (risky) Color.fromRgb(if (dark) 0xC93246 else 0xC41E3A, 1.0) else primary;
        const label_ink = if (dark && !risky) Color.fromRgb(0x111318, 1.0) else white;
        if (grid.overlay_hover == OverlayHoverTarget.PasteConfirm) {
            confirm_fill = Color.overSrgb(confirm_fill, label_ink, 0.08);
        }
        pushOverlayQuad(
            fb, layout.confirm_btn, layout.card, clip_ix, OVERLAY_DRAW_BAND, true, true,
            9.0, 0.0, confirm_fill, Color.clear(), 0.0, 0.0, 0.0, 0.0,
        )?;
        const confirm_label: string = if (risky) "Paste Anyway" else "Paste";
        pushOverlayText(fb, layout.confirm_btn, layout.card, confirm_label, 13.0, FACE_MEDIUM, label_ink, true, true)?;
    } else {
        pushOverlayText(
            fb, Rect.init(inner_x, cursor_y, inner_w, 16.0), layout.card,
            PASTE_CARD_HINT, spec.body_size, FACE_REGULAR, quiet, true, true,
        )?;
    }
}

// --- Accessibility Description Builders (1:1 Parity with render.blood) ---

pub fn a11yFindDesc(alloc: std.mem.Allocator, fb_state: FindBarState): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    out.reserve(74 + fb_state.query.len)?;
    out.appendSlice("Find in terminal")?;
    if (fb_state.query.len == 0) {
        out.appendSlice(", empty")?;
        return out;
    }
    out.appendSlice(": ")?;
    out.appendSlice(fb_state.query)?;
    if (fb_state.all_selected) out.appendSlice(", selected")?;
    if (fb_state.matches.len == 0) {
        out.appendSlice(", no matches")?;
    } else {
        out.appendFmt(", {} of {}", .{ fb_state.active + 1, fb_state.matches.len })?;
    }
    return out;
}

pub fn a11yPasteDesc(alloc: std.mem.Allocator, prompt: SafePastePrompt): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    const detail = formatPasteDetail(alloc, prompt)?;
    out.appendSlice("Confirm paste: ")?;
    out.appendSlice(detail.asSlice())?;
    return out;
}

pub fn a11yRootDesc(alloc: std.mem.Allocator, grid: &TerminalRenderGrid): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    out.reserve(96 + grid.title.len)?;
    if (grid.title.len > 0) {
        out.appendSlice("Terminal: ")?;
        out.appendSlice(grid.title)?;
    } else { out.appendSlice("Terminal")?; }
    out.appendFmt(", {}x{}", .{ grid.rowCount(), grid.cols })?;
    switch (grid.cursor.visibility) {
        .Visible => {
            out.appendFmt(", row {}, col {}", .{ grid.cursor.row + 1, grid.cursor.col + 1 })?;
        },
        .ScrolledAway => { out.appendSlice(", scrolled back")?; },
        .Hidden => {},
    }
    return out;
}
