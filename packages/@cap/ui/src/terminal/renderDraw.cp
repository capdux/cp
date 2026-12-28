// Origin: Ported from _ref/blood/pkg/ui/terminal/render.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// 120 FPS GPU terminal renderer emitting directly into `@cap/ui/src/gpu` `FrameBuffers`
// (`QuadInst`, `TriInst`, `StrokeInst`, `ImageInst`, `IconRun`, `TextRun`, `ClipRect`, `text`):
// coalesced background runs, selection & search highlights, block/beam/underline/hollow cursors
// with blink, pixel-snapped cell art, curly/double/dotted/dashed underlines, link hover underlines,
// IME preedit, Kitty images under & over text, custom glyph textures & alpha-span fallbacks,
// prompt gutter marks, scrollbar, dim veil, and frosted overlays.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { decodeUtf8Lossy, encodeUtf8 } from "cap:unicode";
import {
    CAP_ROUND, Color, FACE_MONO, FrameBuffers, IMAGE_DRAW_BAND_SHIFT, IMAGE_OVERLAY_BAND_MASK, ImageId,
    ImageInst, NO_CLIP, QUAD_OVERLAY, QUAD_RECT, RUN_CLIP_INDEX, RUN_OVERLAY, Rect, STROKE_BEZIER,
    STROKE_LINE, TextRun, clipRect, iconEmoji, imageInst, isFiniteF32, linearToSrgbU8, maxF32, minF32,
    quad, quadFlagsForBand, strokeInst, textRun, triSolid,
} from "../gpu/abi.cp";
import { Pt, quadLen } from "../canvas.cp";
import {
    ATTR_BOLD, ATTR_DIM, ATTR_HIDDEN, ATTR_ITALIC, ATTR_OVERLINE, ATTR_REVERSE, ATTR_STRIKE,
    KITTY_PLACEHOLDER, WidthMethod, clusterEndBounded, strWidthRangeWith, strWidthWith,
} from "../tokens/types.cp";
import {
    ArtList, ArtPrim, UnderlineStyle, cellArtLightThickness, cellArtPrims, isCellArt, underlinePrims,
} from "./cellArt.cp";
import {
    GlyphAlphaSpan, LineSize, TermRgb, glyphIsPua, glyphRasterDims, lineSizeEffectiveCols,
    rasterizeCustomGlyph, rasterizedGlyphSpans,
} from "./glyphRaster.cp";
import { MediaSnapshot, MediaTexKey, WantGlyphTex, glyphTexKey } from "./kittyMediaCore.cp";
import { kmDedupWantGlyphs } from "./kittyMediaPlace.cp";
import { MediaCache } from "./kittyMediaAnim.cp";
import {
    ColSpan, CursorShape, CursorVisibility, MatchInk, RN_BAR_WIDTH, RN_HOLLOW_BORDER_W,
    RN_IME_PREEDIT_ALPHA, RN_SAFE_CELL_H, RN_SAFE_CELL_W, RN_SAFE_FONT_PT, RN_UNDERLINE_THICKNESS,
    RnBidiRow, TermCellStyle, TermOverlayKind, TerminalCellRun, TerminalRenderGrid, bidiMirrorBracket,
    rnActiveInk, rnAllSpaces, rnBidiRowMap, rnClampAlpha, rnClusterWidth, rnEffectiveCellInk,
    rnIsColorEmoji, rnLineSelBounds, rnMatchEndsBefore, rnMatchRowSpan, rnNextVisualSeg, rnResolveColor,
    rnResolveRunColors, rnSafeAscent, rnSafeNonneg, rnSafePos, rnSafeScale, rnSelectionSpan,
    rnUnderlineRatio, rnViewportAbsRow, srgbAppearance, srgbToUi,
} from "./renderCore.cp";
import {
    emitFindPillToFrame, emitLinkPreviewToFrame, emitPromptGutterMarksToFrame, emitSafePasteToFrame,
    emitScrollbarToFrame, formatLinkPreview, linkPreviewMaxCells, perceptualDimAlpha,
} from "./renderOverlay.cp";

// --- Render Band Assignment & Telemetry Stats ---

pub const BAND_ROOT_BG: u32 = 0;
pub const BAND_KITTY_BG: u32 = 1;
pub const BAND_CELL_BG: u32 = 2;
pub const BAND_CELL_ART_TEXT: u32 = 3;
pub const BAND_CURSOR_IME: u32 = 4;
pub const BAND_KITTY_FG: u32 = 5;

const RN_MAX_GLYPH_FALLBACK_SPANS: usize = 256;
const RN_MAX_INLINE_FALLBACK_GLYPHS: usize = 16;
const RN_MAX_INLINE_FALLBACK_POINTS: usize = 512;

/// Structured per-frame GPU emission metrics returned by `renderTerminalPaneToFrame`.
pub struct TermRenderStats {
    bg_quads: u32 = 0,
    sel_quads: u32 = 0,
    match_quads: u32 = 0,
    art_quads: u32 = 0,
    art_strokes: u32 = 0,
    art_tris: u32 = 0,
    text_runs: u32 = 0,
    emoji_icons: u32 = 0,
    custom_glyph_images: u32 = 0,
    custom_glyph_fallback_quads: u32 = 0,
    cursor_quads: u32 = 0,
    ime_quads: u32 = 0,
    kitty_bg_images: u32 = 0,
    kitty_fg_images: u32 = 0,
}

struct RnVecPrim {
    prim: ArtPrim,
    color: TermRgb,
    x_off: f32,
}

struct RnDeferredEmoji {
    x: f32 = 0.0,
    span_w: f32 = 0.0,
    byte_off: u32 = 0,
    byte_len: u32 = 0,
    is_dim: bool = false,
}

struct RnDeferredGlyph {
    x: f32 = 0.0,
    box_w_pt: f32 = 0.0,
    img_id: ImageId = ImageId.none(),
}

struct PanePaletteCtx {
    base_fg: TermRgb = TermRgb{},
    base_bg: TermRgb = TermRgb{},
    eff_cursor: TermRgb = TermRgb{},
    eff_cursor_text: TermRgb = TermRgb{},
    line_sr: u64 = 0,
    line_er: u64 = 0,
}

struct SelectionPaint {
    rgb: TermRgb = TermRgb{},
    alpha: f32 = 0.34,
}

struct ImeColors {
    fill: Color = Color.clear(),
    fg: TermRgb = TermRgb{},
}

// --- Palette, Cursor Visibility, Selection & Helper Math ---

fn rnCursorVisibleNow(grid: &TerminalRenderGrid, blink: bool): bool {
    return !blink || !grid.cursor_blink_enabled || grid.cursor_blink_on || !grid.focused;
}

fn rnSelectionPaint(grid: &TerminalRenderGrid): SelectionPaint {
    const sel_bg = grid.selection_bg_override ?? grid.theme.selection_bg;
    const sel_alpha: f32 = if (grid.selection_bg_override != null && grid.selection_fg_override != null)
        1.0
    else
        rnClampAlpha(grid.theme.selection_alpha, 1.0, 0.0);
    return SelectionPaint{ rgb: sel_bg, alpha: sel_alpha };
}

fn rnImePreeditColors(grid: &TerminalRenderGrid, base_bg: TermRgb, base_fg: TermRgb): ImeColors {
    const sp = rnSelectionPaint(grid);
    const fill = Color.overSrgb(srgbToUi(base_bg, RN_IME_PREEDIT_ALPHA), srgbToUi(sp.rgb, 1.0), sp.alpha);
    const fg = grid.selection_fg_override ?? base_fg;
    return ImeColors{ fill: fill, fg: fg };
}

fn rnPanePaletteAndLines(grid: &TerminalRenderGrid): PanePaletteCtx {
    const eff_fg = grid.palette.fg;
    const eff_bg = grid.palette.bg;
    const eff_cursor = grid.palette.cursor;
    const eff_cursor_text = grid.palette.bg_override ?? grid.theme.cursor_text;
    const base_fg = if (grid.reverse_video) eff_bg else eff_fg;
    const base_bg = if (grid.reverse_video) eff_fg else eff_bg;
    let line_sr: u64 = 0;
    let line_er: u64 = 0;
    if (sel := grid.selection) {
        if (sel.kind == .Line) {
            const ord = sel.ordered();
            const bounds = rnLineSelBounds(grid, ord.start.abs_row, ord.end.abs_row);
            line_sr = bounds.c0;
            line_er = bounds.c1;
        }
    }
    return PanePaletteCtx{
        base_fg: base_fg,
        base_bg: base_bg,
        eff_cursor: eff_cursor,
        eff_cursor_text: eff_cursor_text,
        line_sr: line_sr,
        line_er: line_er,
    };
}

fn rnFontFaceForStyle(grid: &TerminalRenderGrid, style: TermCellStyle): u8 {
    const bold = style.hasAttr(ATTR_BOLD);
    const italic = style.hasAttr(ATTR_ITALIC);
    if (bold && italic && grid.bold_italic_face != FACE_MONO) return grid.bold_italic_face;
    if (bold) return grid.bold_face;
    if (italic) return grid.italic_face;
    return grid.mono_face;
}

@inline
fn rnIsCustomGlyphBase(cp: u32, cp_len: usize, single_cp: bool): bool {
    return cp_len > 0 && glyphIsPua(cp) && (single_cp || cp != KITTY_PLACEHOLDER);
}

fn rnRunIsAllPlaceholder(media: &MediaSnapshot, row_idx: u64, start_col: u64, end_col: u64): bool {
    let c = start_col;
    while (c < end_col) : (c += 1) { if (!media.hasVirtualPlaceholder(row_idx, c)) return false; }
    return true;
}

@inline
fn rnVisColOpt(bidi: &RnBidiRow, col: u64): u64 { return if (bidi.isActive()) bidi.visCol(col) else col; }

@inline
fn rnIsRtlOpt(bidi: &RnBidiRow, col: u64): bool { return if (bidi.isActive()) bidi.isRtlCol(col) else false; }

// --- Low-Level GPU Instance Push Helpers ---

fn emitRectQuad(
    fb: *FrameBuffers, rect: Rect, clip_rect: Rect, clip_ix: u32, band: u32, radius: f32, border_w: f32,
    fill: Color, border_col: Color
): void ! RaiiColError {
    if (!(rect.w > 0.0 && rect.h > 0.0)) return;
    let q = quad(
        rect, clip_rect, QUAD_RECT, quadFlagsForBand(band, false),
        radius, border_w, fill, border_col, 0.0, 0.0, 0.0, 1.0,
    );
    if (clip_ix != NO_CLIP) q = q.withClipIx(clip_ix);
    fb.quads.push(q)?;
}

fn emitColSpanQuads(
    fb: *FrameBuffers, bidi_opt: &RnBidiRow, origin_x: f32, origin_y: f32, c0: u64, c1: u64, y_off: f32,
    h: f32, step_cw: f32, fill: Color, radius: f32, clip_rect: Rect, clip_ix: u32, band: u32, counter: *u32
): void ! RaiiColError {
    if (c1 <= c0) return;
    if (bidi_opt.isActive()) {
        let c = c0;
        while (c < c1) {
            const seg = rnNextVisualSeg(bidi_opt, c, c1);
            emitRectQuad(
                fb,
                Rect.init(origin_x + (seg.seg_lo as f32) * step_cw, origin_y + y_off, ((seg.seg_hi - seg.seg_lo + 1) as f32) * step_cw, h),
                clip_rect, clip_ix, band, radius, 0.0, fill, Color.clear(),
            )?;
            counter.* += 1;
            c = seg.next_c;
        }
    } else {
        emitRectQuad(
            fb,
            Rect.init(origin_x + (c0 as f32) * step_cw, origin_y + y_off, ((c1 - c0) as f32) * step_cw, h),
            clip_rect, clip_ix, band, radius, 0.0, fill, Color.clear(),
        )?;
        counter.* += 1;
    }
}

fn emitTextRunAt(
    fb: *FrameBuffers, x: f32, y: f32, alloc_w: f32, text_h: f32, slide_y: f32, text: []const u8,
    size_pt: f32, face: u8, fg: TermRgb, clip_rect: Rect, stats: *TermRenderStats
): void ! RaiiColError {
    if (text.len == 0 || rnAllSpaces(text)) return;
    const off: u32 = fb.text.len as u32;
    fb.text.appendSlice(text)?;
    let run = textRun(
        Rect.init(x, y, alloc_w, text_h),
        clip_rect, off, text.len as u32, size_pt, face, 0,
        fg.r, fg.g, fg.b, 255,
    );
    if (slide_y != 0.0) run = run.shifted(0.0, slide_y, 0.0);
    fb.runs.push(run)?;
    stats.text_runs += 1;
}

fn pushArtPrimOrQueue(
    fb: *FrameBuffers, prim: ArtPrim, color: TermRgb, row_x: f32, row_y: f32, x_off: f32, clip_rect: Rect,
    clip_ix: u32, vec_prims: *ManagedVec<RnVecPrim>, stats: *TermRenderStats
): void ! RaiiColError {
    switch (prim) {
        .Rect r => {
            const a = if (r.alpha < 0.0) 0.0 else if (r.alpha > 1.0) 1.0 else r.alpha;
            if (r.w > 0.0 && r.h > 0.0 && a > 0.0) {
                emitRectQuad(
                    fb,
                    Rect.init(row_x + x_off + r.x, row_y + r.y, r.w, r.h),
                    clip_rect, clip_ix, BAND_CELL_ART_TEXT, 0.0, 0.0,
                    srgbToUi(color, a), Color.clear(),
                )?;
                stats.art_quads += 1;
            }
        },
        .Line _, .Quad _, .Tri _ => {
            vec_prims.push(RnVecPrim{ prim: prim, color: color, x_off: x_off })?;
        },
    }
}

fn emitUnderlineSpan(
    fb: *FrameBuffers, bidi_opt: &RnBidiRow, row_x: f32, row_y: f32, c0: u64, c1: u64,
    u_style: UnderlineStyle, step_cw: f32, ch: f32, baseline_ratio: f32, color: TermRgb, clip_rect: Rect,
    clip_ix: u32, ul_buf: *ManagedVec<ArtPrim>, vec_prims: *ManagedVec<RnVecPrim>, stats: *TermRenderStats
): void ! RaiiColError {
    if (c1 <= c0 || u_style == UnderlineStyle.None) return;
    if (bidi_opt.isActive()) {
        let c = c0;
        while (c < c1) {
            const seg = rnNextVisualSeg(bidi_opt, c, c1);
            ul_buf.clearRetainingCapacity();
            underlinePrims(u_style, seg.seg_hi - seg.seg_lo + 1, step_cw, ch, baseline_ratio, ul_buf)?;
            const x = (seg.seg_lo as f32) * step_cw;
            const ps = ul_buf.asSlice();
            let i: usize = 0;
            while (i < ps.len) : (i += 1) {
                pushArtPrimOrQueue(fb, ps[i], color, row_x, row_y, x, clip_rect, clip_ix, vec_prims, stats)?;
            }
            c = seg.next_c;
        }
    } else {
        ul_buf.clearRetainingCapacity();
        underlinePrims(u_style, c1 - c0, step_cw, ch, baseline_ratio, ul_buf)?;
        const x = (c0 as f32) * step_cw;
        const ps = ul_buf.asSlice();
        let i: usize = 0;
        while (i < ps.len) : (i += 1) {
            pushArtPrimOrQueue(fb, ps[i], color, row_x, row_y, x, clip_rect, clip_ix, vec_prims, stats)?;
        }
    }
}

fn emitVecPrimsToFrame(
    fb: *FrameBuffers, row_x: f32, row_y: f32, clip_ix: u32, vec_prims: []const RnVecPrim,
    stats: *TermRenderStats
): void ! RaiiColError {
    let i: usize = 0;
    while (i < vec_prims.len) : (i += 1) {
        const item = vec_prims[i];
        const ink = srgbToUi(item.color, 1.0);
        const ox = row_x + item.x_off;
        switch (item.prim) {
            .Line l => {
                const x0 = ox + l.x0;
                const y0 = row_y + l.y0;
                const x1 = ox + l.x1;
                const y1 = row_y + l.y1;
                const dx = x1 - x0;
                const dy = y1 - y0;
                const seg_len = @sqrt(dx * dx + dy * dy);
                if (isFiniteF32(seg_len) && seg_len > 0.0) {
                    const st = strokeInst(
                        x0, y0, (x0 + x1) * 0.5, (y0 + y1) * 0.5, x1, y1,
                        maxF32(0.5, l.thickness * 0.5), seg_len, 0.0, 1.0, 0.0, 0.0, 0,
                        STROKE_LINE, 0, ink, 1.0, clip_ix,
                    ).withBand(BAND_CELL_ART_TEXT);
                    fb.strokes.push(st)?;
                    stats.art_strokes += 1;
                }
            },
            .Quad q => {
                const p0 = Pt.init(ox + q.x0, row_y + q.y0);
                const ctrl = Pt.init(ox + q.cx, row_y + q.cy);
                const p1 = Pt.init(ox + q.x1, row_y + q.y1);
                const curve_len = quadLen(p0, ctrl, p1);
                if (isFiniteF32(curve_len) && curve_len > 0.0) {
                    const st = strokeInst(
                        p0.x, p0.y, ctrl.x, ctrl.y, p1.x, p1.y,
                        maxF32(0.5, q.thickness * 0.5), curve_len, 0.0, 1.0, 0.0, 0.0, 0,
                        STROKE_BEZIER, CAP_ROUND, ink, 1.0, clip_ix,
                    ).withBand(BAND_CELL_ART_TEXT);
                    fb.strokes.push(st)?;
                    stats.art_strokes += 1;
                }
            },
            .Tri t => {
                const tri = triSolid(
                    ox + t.x0, row_y + t.y0,
                    ox + t.x1, row_y + t.y1,
                    ox + t.x2, row_y + t.y2,
                    ink, 1.0, clip_ix, t.flags,
                ).withBand(BAND_CELL_ART_TEXT);
                fb.tris.push(tri)?;
                stats.art_tris += 1;
            },
            .Rect _ => {},
        }
    }
}

// --- ASCII Runs, Pinned Runs, Cell Art, Custom Glyphs & Emoji ---

fn emitAsciiRunToFrame(
    fb: *FrameBuffers, run: &TerminalCellRun, row_x: f32, row_y: f32, vis_cols: u64, step_cw: f32,
    text_h: f32, slide_y: f32, per_cell: bool, size_pt: f32, face: u8, fg: TermRgb, block_cursor_col: u64?,
    cursor_text: TermRgb, sel_span: ColSpan?, sel_fg_override: TermRgb?, active: MatchInk?,
    bidi_opt: &RnBidiRow, clip_rect: Rect, stats: *TermRenderStats
): void ! RaiiColError {
    const text = run.textSlice();
    if (text.len == 0 || run.start_col >= vis_cols) return;
    const max_len: usize = (vis_cols - run.start_col) as usize;
    const limit: usize = if (text.len > max_len) max_len else text.len;
    if (per_cell) {
        let i: usize = 0;
        while (i < limit) : (i += 1) {
            if (text[i] != ' ') {
                const col = run.start_col + (i as u64);
                const vc = rnVisColOpt(bidi_opt, col);
                const ink = rnEffectiveCellInk(col, 1, fg, block_cursor_col, cursor_text, sel_span, sel_fg_override, active);
                let ch_buf: [4]u8 = [0; 4];
                if (rnIsRtlOpt(bidi_opt, col)) {
                    const mcp = bidiMirrorBracket(text[i] as u32);
                    const elen = encodeUtf8(mcp, ch_buf[0..]) catch 0;
                    emitTextRunAt(fb, row_x + (vc as f32) * step_cw, row_y, step_cw * 2.0, text_h, slide_y, ch_buf[0..elen], size_pt, face, ink, clip_rect, stats)?;
                } else {
                    emitTextRunAt(fb, row_x + (vc as f32) * step_cw, row_y, step_cw * 2.0, text_h, slide_y, text[i .. i + 1], size_pt, face, ink, clip_rect, stats)?;
                }
            }
        }
        return;
    }
    let cursor_hits = false;
    if (cc := block_cursor_col) cursor_hits = cc >= run.start_col && cc < run.start_col + (limit as u64);
    let sel_hits = false;
    if (sel_fg_override != null) {
        if (sp := sel_span) sel_hits = run.start_col < sp.c1 && run.start_col + (limit as u64) > sp.c0;
    }
    let match_hits = false;
    if (hit := active) match_hits = run.start_col < hit.end && run.start_col + (limit as u64) > hit.start;
    if (!cursor_hits && !sel_hits && !match_hits) {
        const span_cols: u64 = if (run.end_col > run.start_col) (run.end_col - run.start_col) else (limit as u64);
        const draw_cols: u64 = if (span_cols > (max_len as u64)) (max_len as u64) else span_cols;
        emitTextRunAt(
            fb,
            row_x + (run.start_col as f32) * step_cw,
            row_y,
            (draw_cols as f32) * step_cw + step_cw * 2.0,
            text_h, slide_y, text[0..limit], size_pt, face, fg, clip_rect, stats,
        )?;
        return;
    }

    // Split run into contiguous segments sharing resolved ink.
    let seg_start: usize = 0;
    while (seg_start < limit) {
        const seg_ink = rnEffectiveCellInk(run.start_col + (seg_start as u64), 1, fg, block_cursor_col, cursor_text, sel_span, sel_fg_override, active);
        let seg_end = seg_start + 1;
        while (seg_end < limit) : (seg_end += 1) {
            const next_ink = rnEffectiveCellInk(run.start_col + (seg_end as u64), 1, fg, block_cursor_col, cursor_text, sel_span, sel_fg_override, active);
            if (!next_ink.eql(seg_ink)) break;
        }
        const seg_len = seg_end - seg_start;
        emitTextRunAt(
            fb,
            row_x + ((run.start_col + (seg_start as u64)) as f32) * step_cw,
            row_y,
            (seg_len as f32) * step_cw + step_cw * 2.0,
            text_h, slide_y, text[seg_start..seg_end], size_pt, face, seg_ink, clip_rect, stats,
        )?;
        seg_start = seg_end;
    }
}

fn collectPinnedCellArtToFrame(
    fb: *FrameBuffers, run: &TerminalCellRun, row_x: f32, row_y: f32, vis_cols: u64, step_cw: f32, ch: f32,
    fg: TermRgb, method: WidthMethod, media: &MediaSnapshot, bidi_opt: &RnBidiRow, block_cursor_col: u64?,
    cursor_text: TermRgb, sel_span: ColSpan?, sel_fg_override: TermRgb?, active: MatchInk?, clip_rect: Rect,
    clip_ix: u32, vec_prims: *ManagedVec<RnVecPrim>, stats: *TermRenderStats
): void ! RaiiColError {
    const text = run.textSlice();
    const r_end = if (run.end_col > vis_cols) vis_cols else run.end_col;
    const has_glyphs = media.glyph_entries.len > 0;
    let at: usize = 0;
    let cur_col = run.start_col;
    while (at < text.len && cur_col < r_end) {
        const next = clusterEndBounded(text, at, text.len);
        const st = decodeUtf8Lossy(text, at);
        const cp = st.codepoint;
        const cp_len: usize = st.len as usize;
        const single_cp = cp_len > 0 && at + cp_len == next;
        if (has_glyphs && rnIsCustomGlyphBase(cp, cp_len, single_cp) && media.findGlyph(cp) != null) {
            cur_col += rnClusterWidth(text, at, next, method);
        } else if (single_cp && isCellArt(cp)) {
            const ink = rnEffectiveCellInk(cur_col, 1, fg, block_cursor_col, cursor_text, sel_span, sel_fg_override, active);
            const list = cellArtPrims(cp, step_cw, ch);
            const x = (rnVisColOpt(bidi_opt, cur_col) as f32) * step_cw;
            let pi: usize = 0;
            while (pi < list.length()) : (pi += 1) {
                if (prim := list.get(pi)) {
                    pushArtPrimOrQueue(fb, prim, ink, row_x, row_y, x, clip_rect, clip_ix, vec_prims, stats)?;
                }
            }
            cur_col += 1;
        } else { cur_col += rnClusterWidth(text, at, next, method); }
        at = if (next > at) next else (at + 1);
    }
}

fn emitAlphaSpansToFrame(
    fb: *FrameBuffers, row_x: f32, row_y: f32, x: f32, ink: TermRgb, spans: []const GlyphAlphaSpan,
    clip_rect: Rect, clip_ix: u32, stats: *TermRenderStats
): void ! RaiiColError {
    let i: usize = 0;
    while (i < spans.len) : (i += 1) {
        const sp = spans[i];
        emitRectQuad(
            fb,
            Rect.init(row_x + x + sp.x_pt, row_y + sp.y_pt, sp.w_pt, sp.h_pt),
            clip_rect, clip_ix, BAND_CELL_ART_TEXT, 0.0, 0.0,
            srgbToUi(ink, sp.alpha), Color.clear(),
        )?;
        stats.custom_glyph_fallback_quads += 1;
    }
}

fn emitCustomGlyphToFrame(
    alloc: std.mem.Allocator, fb: *FrameBuffers, deferred_glyphs: *ManagedVec<RnDeferredGlyph>,
    fallback_budget: *usize, media: &MediaSnapshot, cache: &MediaCache, entry_idx: usize, cp: u32,
    row_x: f32, row_y: f32, x: f32, box_w_pt: f32, ch: f32, ascent_pt: f32, scale_factor: f32,
    line_size: LineSize, ink: TermRgb, clip_rect: Rect, clip_ix: u32, stats: *TermRenderStats
): void ! RaiiColError {
    const dims = glyphRasterDims(box_w_pt, ch, scale_factor);
    if (dims.width == 0 || dims.height == 0) return;
    const entry = &media.glyph_entries.asSlice()[entry_idx];
    const key = glyphTexKey(cp, ink, dims.width, dims.height, ascent_pt, line_size, entry.gen);
    if (img_id := cache.lookup(key)) {
        deferred_glyphs.push(RnDeferredGlyph{ x: x, box_w_pt: box_w_pt, img_id: img_id })?;
        return;
    }
    if (fi := cache.findFallbackGlyph(key)) {
        emitAlphaSpansToFrame(fb, row_x, row_y, x, ink, cache.fallbackSpansAt(fi), clip_rect, clip_ix, stats)?;
        return;
    }
    if (cache.isGlyphRasterFailed(key)) return;
    if (fallback_budget.* == 0 || entry.outline.points.len > RN_MAX_INLINE_FALLBACK_POINTS) return;
    fallback_budget.* -= 1;
    const rg_opt = rasterizeCustomGlyph(alloc, entry, ink, box_w_pt, ch, ascent_pt, scale_factor, line_size)?;
    if (rg_opt != null) {
        let rg_own = rg_opt.?;
        const spans = rasterizedGlyphSpans(alloc, &rg_own, box_w_pt, ch, RN_MAX_GLYPH_FALLBACK_SPANS)?;
        emitAlphaSpansToFrame(fb, row_x, row_y, x, ink, spans.asSlice(), clip_rect, clip_ix, stats)?;
    }
}

fn emitPinnedRunToFrame(
    alloc: std.mem.Allocator, fb: *FrameBuffers, deferred_emojis: *ManagedVec<RnDeferredEmoji>,
    deferred_glyphs: *ManagedVec<RnDeferredGlyph>, fallback_budget: *usize, grid: &TerminalRenderGrid,
    media: &MediaSnapshot, cache: &MediaCache, run: &TerminalCellRun, row_idx: u64, row_x: f32, row_y: f32,
    vis_cols: u64, step_cw: f32, ch: f32, text_h: f32, slide_y: f32, ascent_pt: f32, scale_factor: f32,
    line_size: LineSize, size_pt: f32, face: u8, fg: TermRgb, is_dim: bool, block_cursor_col: u64?,
    cursor_text: TermRgb, sel_span: ColSpan?, active: MatchInk?, bidi_opt: &RnBidiRow, clip_rect: Rect,
    clip_ix: u32, stats: *TermRenderStats
): void ! RaiiColError {
    const text = run.textSlice();
    const r_end = if (run.end_col > vis_cols) vis_cols else run.end_col;
    const has_virtual = media.virtual_runs.len > 0;
    const has_glyphs = media.glyph_entries.len > 0;
    let at: usize = 0;
    let cur_col = run.start_col;
    while (at < text.len && cur_col < r_end) {
        const next = clusterEndBounded(text, at, text.len);
        const st = decodeUtf8Lossy(text, at);
        const cp = st.codepoint;
        const cp_len: usize = st.len as usize;
        const single_cp = cp_len > 0 && at + cp_len == next;
        if (has_virtual && cp == KITTY_PLACEHOLDER && media.hasVirtualPlaceholder(row_idx, cur_col)) {
            cur_col += 1;
        } else if (has_glyphs && rnIsCustomGlyphBase(cp, cp_len, single_cp)) {
            if (ei := media.findGlyph(cp)) {
                const step = rnClusterWidth(text, at, next, grid.width_method);
                const x = (rnVisColOpt(bidi_opt, cur_col) as f32) * step_cw;
                const ink = rnEffectiveCellInk(cur_col, step, fg, block_cursor_col, cursor_text, sel_span, grid.selection_fg_override, active);
                emitCustomGlyphToFrame(
                    alloc, fb, deferred_glyphs, fallback_budget, media, cache, ei, cp,
                    row_x, row_y, x, (step as f32) * step_cw, ch, ascent_pt, scale_factor, line_size,
                    ink, clip_rect, clip_ix, stats,
                )?;
                cur_col += step;
            } else {
                const step = rnClusterWidth(text, at, next, grid.width_method);
                const x = (rnVisColOpt(bidi_opt, cur_col) as f32) * step_cw;
                const ink = rnEffectiveCellInk(cur_col, step, fg, block_cursor_col, cursor_text, sel_span, grid.selection_fg_override, active);
                emitTextRunAt(fb, row_x + x, row_y, (step as f32) * step_cw + step_cw * 4.0, text_h, slide_y, text[at..next], size_pt, face, ink, clip_rect, stats)?;
                cur_col += step;
            }
        } else if (single_cp && isCellArt(cp)) {
            cur_col += 1;
        } else {
            const step = rnClusterWidth(text, at, next, grid.width_method);
            const x = (rnVisColOpt(bidi_opt, cur_col) as f32) * step_cw;
            const cluster = text[at..next];
            if (grid.color_emoji_icons && rnIsColorEmoji(cluster)) {
                const off: u32 = fb.text.len as u32;
                fb.text.appendSlice(cluster)?;
                deferred_emojis.push(RnDeferredEmoji{
                    x: x,
                    span_w: (step as f32) * step_cw,
                    byte_off: off,
                    byte_len: cluster.len as u32,
                    is_dim: is_dim,
                })?;
            } else {
                const ink = rnEffectiveCellInk(cur_col, step, fg, block_cursor_col, cursor_text, sel_span, grid.selection_fg_override, active);
                if (rnIsRtlOpt(bidi_opt, cur_col) && bidiMirrorBracket(cp) != cp) {
                    let mirrored = OwnedBytes.init(alloc);
                    let enc: [4]u8 = [0; 4];
                    const elen = encodeUtf8(bidiMirrorBracket(cp), enc[0..]) catch 0;
                    mirrored.appendSlice(enc[0..elen])?;
                    if (cp_len > 0 && at + cp_len < next) mirrored.appendSlice(text[at + cp_len .. next])?;
                    emitTextRunAt(fb, row_x + x, row_y, (step as f32) * step_cw + step_cw * 4.0, text_h, slide_y, mirrored.asSlice(), size_pt, face, ink, clip_rect, stats)?;
                } else {
                    emitTextRunAt(fb, row_x + x, row_y, (step as f32) * step_cw + step_cw * 4.0, text_h, slide_y, cluster, size_pt, face, ink, clip_rect, stats)?;
                }
            }
            cur_col += step;
        }
        at = if (next > at) next else (at + 1);
    }
}

// --- Custom Glyph Collector & Kitty Graphics Layer Emission ---

/// Collects deduplicated custom-glyph texture descriptors needed to render `grid`.
pub fn collectWantGlyphs(
    alloc: std.mem.Allocator, grid: &TerminalRenderGrid, media: &MediaSnapshot, out: *ManagedVec<WantGlyphTex>
): void ! RaiiColError {
    out.clearRetainingCapacity();
    if (media.glyph_entries.len == 0) return;
    const cw = rnSafePos(grid.metrics.cell_w, RN_SAFE_CELL_W);
    const ch = rnSafePos(grid.metrics.cell_h, RN_SAFE_CELL_H);
    const ascent_pt = rnSafeAscent(ch, grid.metrics.ascent);
    const scale_factor = rnSafeScale(grid.metrics.scale_factor);
    const pal_ctx = rnPanePaletteAndLines(grid);
    const has_virtual = media.virtual_runs.len > 0;
    const rows = grid.rowCount();
    const cols = grid.cols;
    const rslice = grid.rows.asSlice();
    let row_idx: u64 = 0;
    while (row_idx < rows) : (row_idx += 1) {
        const row = &rslice[row_idx as usize];
        const line_size = row.line_size;
        const step_cw = if (line_size.isDoubleWidth()) (cw * 2.0) else cw;
        const vis_cols = lineSizeEffectiveCols(cols, line_size);
        const abs_row = rnViewportAbsRow(grid.scroll, row_idx);
        let sel_span: ColSpan? = null;
        if (grid.selection_fg_override != null) {
            if (sel := grid.selection) {
                sel_span = rnSelectionSpan(alloc, grid, sel, row_idx, abs_row, cols, pal_ctx.line_sr, pal_ctx.line_er)?;
            }
        }
        const active = rnActiveInk(grid, abs_row, cols);
        let block_cursor_col: u64? = null;
        if (grid.cursor.visibility == CursorVisibility.Visible) {
            if (grid.cursor.row == row_idx && grid.cursor.col < vis_cols
                && rnCursorVisibleNow(grid, grid.cursor.blink) && grid.focused
                && grid.cursor.shape == CursorShape.Block) {
                block_cursor_col = grid.cursor.col;
            }
        }
        const runs = row.runs.asSlice();
        let ri: usize = 0;
        while (ri < runs.len) : (ri += 1) {
            const run = &runs[ri];
            if (!run.pinned || run.end_col <= run.start_col || run.start_col >= vis_cols || run.style.hasAttr(ATTR_HIDDEN)) {
                continue;
            }
            const r_end = if (run.end_col > vis_cols) vis_cols else run.end_col;
            const cols_res = rnResolveRunColors(&grid.palette, grid.min_contrast, run.style, pal_ctx.base_fg, pal_ctx.base_bg);
            const text = run.textSlice();
            let at: usize = 0;
            let cur_col = run.start_col;
            while (at < text.len && cur_col < r_end) {
                const next = clusterEndBounded(text, at, text.len);
                const st = decodeUtf8Lossy(text, at);
                const cp = st.codepoint;
                const cp_len: usize = st.len as usize;
                const single_cp = cp_len > 0 && at + cp_len == next;
                if (has_virtual && cp == KITTY_PLACEHOLDER && media.hasVirtualPlaceholder(row_idx, cur_col)) {
                    cur_col += 1;
                } else {
                    const step = rnClusterWidth(text, at, next, grid.width_method);
                    if (rnIsCustomGlyphBase(cp, cp_len, single_cp)) {
                        if (ei := media.findGlyph(cp)) {
                            const box_w_pt = (step as f32) * step_cw;
                            const dims = glyphRasterDims(box_w_pt, ch, scale_factor);
                            if (dims.width > 0 && dims.height > 0) {
                                const ink = rnEffectiveCellInk(cur_col, step, cols_res.fg, block_cursor_col, pal_ctx.eff_cursor_text, sel_span, grid.selection_fg_override, active);
                                const key = glyphTexKey(cp, ink, dims.width, dims.height, ascent_pt, line_size, media.glyph_entries.asSlice()[ei].gen);
                                out.push(WantGlyphTex{
                                    cp: cp,
                                    fg: ink,
                                    box_w_pt: box_w_pt,
                                    box_h_pt: ch,
                                    ascent_pt: ascent_pt,
                                    scale_factor: scale_factor,
                                    line_size: line_size,
                                    tex_key: key,
                                })?;
                            }
                        }
                    }
                    cur_col += step;
                }
                at = if (next > at) next else (at + 1);
            }
        }
    }
    kmDedupWantGlyphs(alloc, out)?;
}

/// Emits visible Kitty graphics placements for either background (`want_fg=false`, `z < 0`)
/// or foreground (`want_fg=true`, `z >= 0`) directly into `FrameBuffers.images`.
pub fn emitKittyLayerToFrame(
    fb: *FrameBuffers, media: &MediaSnapshot, cache: &MediaCache, want_fg: bool, overlay: bool, pad_x: f32,
    pad_y: f32, grid_w: f32, grid_h: f32, clip_ix: u32, stats: *TermRenderStats
): void ! RaiiColError {
    const draws = media.draws.asSlice();
    if (draws.len == 0 || !(grid_w > 0.0) || !(grid_h > 0.0)) return;
    const grid_clip = Rect.init(pad_x, pad_y, grid_w, grid_h);
    const band: u32 = if (want_fg) BAND_KITTY_FG else BAND_KITTY_BG;
    const img_flags: u32 = (if (overlay) QUAD_OVERLAY else 0) | ((band << IMAGE_DRAW_BAND_SHIFT) & IMAGE_OVERLAY_BAND_MASK);
    let i: usize = 0;
    while (i < draws.len) : (i += 1) {
        const d = draws[i];
        if ((d.z_index >= 0) != want_fg) continue;
        if (!isFiniteF32(d.w_pt) || !isFiniteF32(d.h_pt) || !(d.w_pt > 0.0) || !(d.h_pt > 0.0)) continue;
        if (img_id := cache.lookup(d.tex_key)) {
            const ix = pad_x + rnSafeNonneg(d.x_pt);
            const iy = pad_y + rnSafeNonneg(d.y_pt);
            let inst = imageInst(Rect.init(ix, iy, d.w_pt, d.h_pt), grid_clip, img_id, img_flags, 1.0);
            if (clip_ix != NO_CLIP) inst = inst.withClipIx(clip_ix);
            fb.images.push(inst)?;
            if (want_fg) stats.kitty_fg_images += 1 else stats.kitty_bg_images += 1;
        }
    }
}

// --- Single Row & Full Pane 120 FPS GPU Frame Emission ---

fn emitRowToFrame(
    alloc: std.mem.Allocator, fb: *FrameBuffers, grid: &TerminalRenderGrid, media: &MediaSnapshot,
    cache: &MediaCache, row_idx: u64, cols: u64, pad_x: f32, pad_y: f32, cw: f32, ch: f32,
    baseline_ratio: f32, font_size_pt: f32, pal_ctx: PanePaletteCtx, match_cursor: *usize,
    fallback_budget: *usize, grid_clip_ix: u32, stats: *TermRenderStats
): void ! RaiiColError {
    const row = &grid.rows.asSlice()[row_idx as usize];
    const row_w = (cols as f32) * cw;
    const row_x = pad_x;
    const row_y = pad_y + (row_idx as f32) * ch;
    const row_clip = Rect.init(row_x, row_y, row_w, ch);
    const abs_row = rnViewportAbsRow(grid.scroll, row_idx);
    const line_size = row.line_size;
    const is_dw = line_size.isDoubleWidth();
    const is_dh = line_size.isDoubleHeight();
    const step_cw = if (is_dw) (cw * 2.0) else cw;
    const vis_cols = lineSizeEffectiveCols(cols, line_size);
    const bidi_opt = (rnBidiRowMap(alloc, grid, row_idx, vis_cols)?) ?? RnBidiRow.empty(alloc);
    const row_font_pt = if (is_dh) (font_size_pt * 2.0) else font_size_pt;
    const text_h = if (is_dh) (ch * 2.0) else ch;
    const slide_y: f32 = if (line_size == LineSize.DoubleHeightBottom) -ch else 0.0;
    const ascent_pt = rnSafeAscent(ch, grid.metrics.ascent);
    const scale_factor = rnSafeScale(grid.metrics.scale_factor);
    const stroke_t = cellArtLightThickness(ch);

    // 1. Background RLE spans.
    const bg_spans = row.bg_spans.asSlice();
    let bi: usize = 0;
    while (bi < bg_spans.len) : (bi += 1) {
        const sp = bg_spans[bi];
        if (sp.end_col > sp.start_col && sp.start_col < vis_cols) {
            const s_end = if (sp.end_col > vis_cols) vis_cols else sp.end_col;
            const bg = rnResolveColor(&grid.palette, sp.color, pal_ctx.base_bg);
            emitColSpanQuads(
                fb, &bidi_opt, row_x, row_y, sp.start_col, s_end, 0.0, ch, step_cw,
                srgbToUi(bg, 1.0), 0.0, row_clip, grid_clip_ix, BAND_CELL_BG, *stats.bg_quads,
            )?;
        }
    }

    // Reversed runs whose fg is Default paint with `base_fg`.
    const runs = row.runs.asSlice();
    let ri: usize = 0;
    while (ri < runs.len) : (ri += 1) {
        const run = &runs[ri];
        if (run.end_col > run.start_col && run.start_col < vis_cols
            && run.style.hasAttr(ATTR_REVERSE) && run.style.fg.isDefault()) {
            const r_end = if (run.end_col > vis_cols) vis_cols else run.end_col;
            emitColSpanQuads(
                fb, &bidi_opt, row_x, row_y, run.start_col, r_end, 0.0, ch, step_cw,
                srgbToUi(pal_ctx.base_fg, 1.0), 0.0, row_clip, grid_clip_ix, BAND_CELL_BG, *stats.bg_quads,
            )?;
        }
    }

    // 2. Selection highlight.
    let sel_span: ColSpan? = null;
    if (sel := grid.selection) {
        if (sp := rnSelectionSpan(alloc, grid, sel, row_idx, abs_row, cols, pal_ctx.line_sr, pal_ctx.line_er)?) {
            sel_span = sp;
            if (sp.c0 < vis_cols) {
                const sc1 = if (sp.c1 > vis_cols) vis_cols else sp.c1;
                const spaint = rnSelectionPaint(grid);
                emitColSpanQuads(
                    fb, &bidi_opt, row_x, row_y, sp.c0, sc1, 0.0, ch, step_cw,
                    srgbToUi(spaint.rgb, spaint.alpha), 0.0, row_clip, grid_clip_ix, BAND_CELL_BG, *stats.sel_quads,
                )?;
            }
        }
    }

    // 3. Search match highlights.
    if (grid.overlay_kind == TermOverlayKind.Find) {
        const matches = grid.find_bar.matches;
        while (match_cursor.* < matches.len && rnMatchEndsBefore(matches[match_cursor.*], abs_row, cols)) {
            match_cursor.* += 1;
        }
        let mi = match_cursor.*;
        while (mi < matches.len) : (mi += 1) {
            const m = matches[mi];
            if (m.abs_row > abs_row) break;
            if (sp := rnMatchRowSpan(m, abs_row, cols)) {
                if (sp.c0 < vis_cols) {
                    const mc1 = if (sp.c1 > vis_cols) vis_cols else sp.c1;
                    const is_active = mi == grid.find_bar.active;
                    const fill_rgb = if (is_active) grid.theme.active_match_bg else grid.theme.match_bg;
                    const alpha: f32 = if (is_active) 0.96 else 0.62;
                    emitColSpanQuads(
                        fb, &bidi_opt, row_x, row_y, sp.c0, mc1, 0.5, maxF32(1.0, ch - 1.0), step_cw,
                        srgbToUi(fill_rgb, alpha), 2.5, row_clip, grid_clip_ix, BAND_CELL_BG, *stats.match_quads,
                    )?;
                }
            }
        }
    }

    // 4. Focused block cursor background (behind text).
    const active = rnActiveInk(grid, abs_row, cols);
    let block_cursor_col: u64? = null;
    if (grid.cursor.visibility == CursorVisibility.Visible) {
        const visible_now = rnCursorVisibleNow(grid, grid.cursor.blink);
        if (grid.cursor.row == row_idx && grid.cursor.col < vis_cols && visible_now
            && grid.focused && grid.cursor.shape == CursorShape.Block) {
            block_cursor_col = grid.cursor.col;
            const cx = row_x + (rnVisColOpt(&bidi_opt, grid.cursor.col) as f32) * step_cw;
            emitRectQuad(
                fb, Rect.init(cx, row_y, step_cw, ch), row_clip, grid_clip_ix,
                BAND_CELL_BG, 0.0, 0.0, srgbToUi(pal_ctx.eff_cursor, 1.0), Color.clear(),
            )?;
            stats.cursor_quads += 1;
        }
    }

    // 5. Cell art rects, underlines, strikethrough, overline, link hover underline.
    let vec_prims = ManagedVec<RnVecPrim>.init(alloc);
    let ul_buf = ManagedVec<ArtPrim>.init(alloc);
    ri = 0;
    while (ri < runs.len) : (ri += 1) {
        const run = &runs[ri];
        if (run.end_col <= run.start_col || run.start_col >= vis_cols || run.style.hasAttr(ATTR_HIDDEN)) continue;
        const r_end = if (run.end_col > vis_cols) vis_cols else run.end_col;
        const cols_res = rnResolveRunColors(&grid.palette, grid.min_contrast, run.style, pal_ctx.base_fg, pal_ctx.base_bg);
        if (run.pinned) {
            collectPinnedCellArtToFrame(
                fb, run, row_x, row_y, vis_cols, step_cw, ch, cols_res.fg, grid.width_method,
                media, &bidi_opt, block_cursor_col, pal_ctx.eff_cursor_text, sel_span,
                grid.selection_fg_override, active, row_clip, grid_clip_ix, *vec_prims, stats,
            )?;
        }
        const skip_deco = run.pinned && media.virtual_runs.len > 0
            && rnRunIsAllPlaceholder(media, row_idx, run.start_col, r_end);
        if (!skip_deco) {
            if (run.style.underline != UnderlineStyle.None) {
                const ul_col = rnResolveColor(&grid.palette, run.style.underline_color, cols_res.fg);
                emitUnderlineSpan(
                    fb, &bidi_opt, row_x, row_y, run.start_col, r_end, run.style.underline,
                    step_cw, ch, baseline_ratio, ul_col, row_clip, grid_clip_ix, *ul_buf, *vec_prims, stats,
                )?;
            }
            if (run.style.hasAttr(ATTR_STRIKE)) {
                emitColSpanQuads(
                    fb, &bidi_opt, row_x, row_y, run.start_col, r_end, ch * 0.52, stroke_t, step_cw,
                    srgbToUi(cols_res.fg, 1.0), 0.0, row_clip, grid_clip_ix, BAND_CELL_ART_TEXT, *stats.art_quads,
                )?;
            }
            if (run.style.hasAttr(ATTR_OVERLINE)) {
                emitColSpanQuads(
                    fb, &bidi_opt, row_x, row_y, run.start_col, r_end, 0.0, stroke_t, step_cw,
                    srgbToUi(cols_res.fg, 1.0), 0.0, row_clip, grid_clip_ix, BAND_CELL_ART_TEXT, *stats.art_quads,
                )?;
            }
        }
    }
    if (hl := grid.hover) {
        if (hl.row == row_idx && hl.end_col > hl.start_col && hl.start_col < vis_cols) {
            const h_end = if (hl.end_col > vis_cols) vis_cols else hl.end_col;
            emitUnderlineSpan(
                fb, &bidi_opt, row_x, row_y, hl.start_col, h_end, UnderlineStyle.Single,
                step_cw, ch, baseline_ratio, grid.theme.link_color, row_clip, grid_clip_ix,
                *ul_buf, *vec_prims, stats,
            )?;
        }
    }

    // 6. Text runs + deferred emoji icons and custom glyph images.
    let deferred_emojis = ManagedVec<RnDeferredEmoji>.init(alloc);
    let deferred_glyphs = ManagedVec<RnDeferredGlyph>.init(alloc);
    ri = 0;
    while (ri < runs.len) : (ri += 1) {
        const run = &runs[ri];
        if (run.end_col <= run.start_col || run.start_col >= vis_cols || run.style.hasAttr(ATTR_HIDDEN)) continue;
        const cols_res = rnResolveRunColors(&grid.palette, grid.min_contrast, run.style, pal_ctx.base_fg, pal_ctx.base_bg);
        const face = rnFontFaceForStyle(grid, run.style);
        if (run.pinned) {
            emitPinnedRunToFrame(
                alloc, fb, *deferred_emojis, *deferred_glyphs, fallback_budget, grid, media, cache,
                run, row_idx, row_x, row_y, vis_cols, step_cw, ch, text_h, slide_y, ascent_pt,
                scale_factor, line_size, row_font_pt, face, cols_res.fg, run.style.hasAttr(ATTR_DIM),
                block_cursor_col, pal_ctx.eff_cursor_text, sel_span, active, &bidi_opt,
                row_clip, grid_clip_ix, stats,
            )?;
        } else {
            emitAsciiRunToFrame(
                fb, run, row_x, row_y, vis_cols, step_cw, text_h, slide_y,
                is_dw || bidi_opt.isActive(), row_font_pt, face, cols_res.fg,
                block_cursor_col, pal_ctx.eff_cursor_text, sel_span, grid.selection_fg_override,
                active, &bidi_opt, row_clip, stats,
            )?;
        }
    }

    // Emit deferred emoji IconRuns.
    const ems = deferred_emojis.asSlice();
    let ei: usize = 0;
    while (ei < ems.len) : (ei += 1) {
        const em = ems[ei];
        const side = minF32(em.span_w, ch);
        if (side > 0.0) {
            const left = row_x + em.x + (em.span_w - side) * 0.5;
            const top = row_y + (ch - side) * 0.5;
            const alpha_u8: u8 = if (em.is_dim) 158 else 255;
            fb.icons.push(iconEmoji(Rect.init(left, top, side, side), row_clip, em.byte_off, em.byte_len, false, alpha_u8).withBand(BAND_CELL_ART_TEXT))?;
            stats.emoji_icons += 1;
        }
    }

    // Emit deferred custom glyph ImageInsts.
    const dgs = deferred_glyphs.asSlice();
    let gi: usize = 0;
    while (gi < dgs.len) : (gi += 1) {
        const dg = dgs[gi];
        let inst = imageInst(Rect.init(row_x + dg.x, row_y, dg.box_w_pt, ch), row_clip, dg.img_id, (BAND_CELL_ART_TEXT << IMAGE_DRAW_BAND_SHIFT), 1.0);
        if (grid_clip_ix != NO_CLIP) inst = inst.withClipIx(grid_clip_ix);
        fb.images.push(inst)?;
        stats.custom_glyph_images += 1;
    }

    // 7. Non-rect vector primitives (Lines, Quad Beziers, Triangles).
    emitVecPrimsToFrame(fb, row_x, row_y, grid_clip_ix, vec_prims.asSlice(), stats)?;

    // 8. Foreground cursor (unfocused hollow block, underline, or beam bar).
    if (grid.cursor.visibility == CursorVisibility.Visible) {
        const visible_now = rnCursorVisibleNow(grid, grid.cursor.blink);
        if (grid.cursor.row == row_idx && grid.cursor.col < vis_cols && visible_now) {
            const cx = row_x + (rnVisColOpt(&bidi_opt, grid.cursor.col) as f32) * step_cw;
            if (!grid.focused) {
                emitRectQuad(
                    fb, Rect.init(cx, row_y, step_cw, ch), row_clip, grid_clip_ix,
                    BAND_CURSOR_IME, 0.0, RN_HOLLOW_BORDER_W,
                    Color.clear(), srgbToUi(pal_ctx.eff_cursor, 0.42),
                )?;
                stats.cursor_quads += 1;
            } else if (grid.cursor.shape == CursorShape.Underline) {
                const uy = row_y + (if (ch > RN_UNDERLINE_THICKNESS) (ch - RN_UNDERLINE_THICKNESS) else 0.0);
                emitRectQuad(
                    fb, Rect.init(cx, uy, step_cw, RN_UNDERLINE_THICKNESS), row_clip, grid_clip_ix,
                    BAND_CURSOR_IME, 0.0, 0.0, srgbToUi(pal_ctx.eff_cursor, 1.0), Color.clear(),
                )?;
                stats.cursor_quads += 1;
            } else if (grid.cursor.shape == CursorShape.Bar) {
                emitRectQuad(
                    fb, Rect.init(cx, row_y, RN_BAR_WIDTH, ch), row_clip, grid_clip_ix,
                    BAND_CURSOR_IME, 0.0, 0.0, srgbToUi(pal_ctx.eff_cursor, 1.0), Color.clear(),
                )?;
                stats.cursor_quads += 1;
            }
        }
    }

    // 9. IME preedit overlay at cursor column (suppressed during password input).
    if (!grid.password_input && grid.ime.active && grid.ime.text.len > 0) {
        if (grid.cursor.visibility == CursorVisibility.Visible && grid.cursor.row == row_idx) {
            const cx = row_x + (rnVisColOpt(&bidi_opt, grid.cursor.col) as f32) * step_cw;
            const disp_cols = strWidthWith(grid.ime.text, grid.width_method);
            const pre_cols: u64 = if (disp_cols == 0) 1 else disp_cols;
            const pre_w = (pre_cols as f32) * step_cw;
            const clamped_cur = if (grid.ime.cursor_byte > grid.ime.text.len) grid.ime.text.len else grid.ime.cursor_byte;
            const caret_cols = strWidthRangeWith(grid.ime.text, 0, clamped_cur, grid.width_method, 0);
            const caret_x = cx + (caret_cols as f32) * step_cw;
            const ime_cols = rnImePreeditColors(grid, pal_ctx.base_bg, pal_ctx.base_fg);
            emitRectQuad(fb, Rect.init(cx, row_y, pre_w, ch), row_clip, grid_clip_ix, BAND_CURSOR_IME, 0.0, 0.0, ime_cols.fill, Color.clear())?;
            emitRectQuad(fb, Rect.init(cx, row_y + (if (ch > 2.0) (ch - 2.0) else 0.0), pre_w, 2.0), row_clip, grid_clip_ix, BAND_CURSOR_IME, 0.0, 0.0, srgbToUi(pal_ctx.eff_cursor, 1.0), Color.clear())?;
            emitRectQuad(fb, Rect.init(caret_x, row_y, RN_BAR_WIDTH, ch), row_clip, grid_clip_ix, BAND_CURSOR_IME, 0.0, 0.0, srgbToUi(pal_ctx.eff_cursor, 1.0), Color.clear())?;
            stats.ime_quads += 3;
            emitTextRunAt(fb, cx, row_y, pre_w + cw * 2.0, ch, 0.0, grid.ime.text, font_size_pt, grid.mono_face, ime_cols.fg, row_clip, stats)?;
        }
    }
}

/// Top-level 120 FPS GPU terminal pane renderer. Emits the entire terminal frame (root backdrop,
/// Kitty background images, all cell rows, prompt gutter marks, Kitty foreground images, overlay
/// scrollbar, unfocused dim veil, link preview, Find pill, and SafePaste card) into `fb`.
pub fn renderTerminalPaneToFrame(
    alloc: std.mem.Allocator, grid: &TerminalRenderGrid, media: &MediaSnapshot, cache: &MediaCache,
    fb: *FrameBuffers
): TermRenderStats ! RaiiColError {
    let stats = TermRenderStats{};
    const cw = rnSafePos(grid.metrics.cell_w, RN_SAFE_CELL_W);
    const ch = rnSafePos(grid.metrics.cell_h, RN_SAFE_CELL_H);
    const pad_x = rnSafeNonneg(grid.metrics.pad_x);
    const pad_y = rnSafeNonneg(grid.metrics.pad_y);
    const font_size_pt = rnSafePos(grid.font_size_pt, RN_SAFE_FONT_PT);
    const baseline_ratio = rnUnderlineRatio(ch, grid.metrics.ascent, grid.metrics.descent);
    const pal_ctx = rnPanePaletteAndLines(grid);
    const rows = grid.rowCount();
    const cols = grid.cols;
    const grid_w = (cols as f32) * cw;
    const grid_h = (rows as f32) * ch;
    const pane_w = rnSafePos(grid.view_width_pt, grid_w + pad_x * 2.0);
    const pane_h = rnSafePos(grid.view_height_pt, grid_h + pad_y * 2.0);
    const pane_rect = Rect.init(0.0, 0.0, pane_w, pane_h);
    const grid_rect = Rect.init(pad_x, pad_y, grid_w, grid_h);
    const pane_clip_ix = fb.clip_index.intern(*fb.clips, clipRect(pane_rect));
    const grid_clip_ix = fb.clip_index.intern(*fb.clips, clipRect(grid_rect));

    // 1. Root pane background.
    const bg_alpha = rnClampAlpha(grid.bg_alpha, 1.0, 1.0);
    const dim_alpha = rnClampAlpha(grid.dim_alpha, 0.85, 0.0);
    emitRectQuad(fb, pane_rect, pane_rect, pane_clip_ix, BAND_ROOT_BG, 0.0, 0.0, srgbToUi(pal_ctx.base_bg, bg_alpha), Color.clear())?;
    stats.bg_quads += 1;

    // 2. Kitty background layer (z_index < 0).
    const has_kitty_draws = media.draws.len > 0;
    if (has_kitty_draws) {
        emitKittyLayerToFrame(fb, media, cache, false, false, pad_x, pad_y, grid_w, grid_h, grid_clip_ix, *stats)?;
    }

    // 3. Initial Find match cursor via binary search.
    let match_cursor: usize = 0;
    if (grid.overlay_kind == TermOverlayKind.Find && cols > 0 && rows > 0 && grid.find_bar.matches.len > 0) {
        const top_abs = rnViewportAbsRow(grid.scroll, 0);
        const max_span_rows: u64 = ((grid.find_bar.query.len as u64) * 2) / cols + 1;
        const min_start: u64 = if (top_abs > max_span_rows) (top_abs - max_span_rows) else 0;
        let lo: usize = 0;
        let hi: usize = grid.find_bar.matches.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (grid.find_bar.matches[mid].abs_row < min_start) lo = mid + 1 else hi = mid;
        }
        match_cursor = lo;
    }

    // 4. All visible terminal rows.
    let fallback_budget: usize = RN_MAX_INLINE_FALLBACK_GLYPHS;
    let r: u64 = 0;
    while (r < rows) : (r += 1) {
        emitRowToFrame(
            alloc, fb, grid, media, cache, r, cols, pad_x, pad_y, cw, ch,
            baseline_ratio, font_size_pt, pal_ctx, *match_cursor, *fallback_budget,
            grid_clip_ix, *stats,
        )?;
    }

    // 5. OSC 133 prompt gutter marks.
    emitPromptGutterMarksToFrame(fb, grid, rows, pad_x, pad_y, ch, pane_rect, pane_clip_ix)?;

    // 6. Hovered link preview computation.
    let link_label = OwnedBytes.init(alloc);
    let link_at_top = false;
    if (grid.overlay_kind != TermOverlayKind.SafePaste) {
        if (hl := grid.hover) {
            const max_cells = linkPreviewMaxCells(grid_w, cw, font_size_pt);
            link_label = formatLinkPreview(alloc, hl.target, max_cells, grid.width_method)?;
            link_at_top = rows > 0 && (hl.row +| 2) >= rows;
        }
    }

    // 7. Kitty foreground layer (z_index >= 0).
    if (has_kitty_draws) {
        const allow_fg_overlay = grid.overlay_kind == TermOverlayKind.None && link_label.len == 0 && dim_alpha == 0.0;
        emitKittyLayerToFrame(fb, media, cache, true, allow_fg_overlay, pad_x, pad_y, grid_w, grid_h, grid_clip_ix, *stats)?;
    }

    // 8. Overlay scrollbar (thumb, prompt ticks, search match ticks).
    emitScrollbarToFrame(fb, grid, pane_w, pad_y, ch, pane_rect, pane_clip_ix)?;

    // 9. Unfocused-split perceptual dim veil.
    if (dim_alpha > 0.0) {
        const veil_alpha = perceptualDimAlpha(dim_alpha, srgbAppearance(pal_ctx.base_bg));
        emitRectQuad(fb, pane_rect, pane_rect, pane_clip_ix, BAND_KITTY_FG, 0.0, 0.0, srgbToUi(pal_ctx.base_bg, veil_alpha), Color.clear())?;
    }

    // 10. Link preview pill & active Find / SafePaste overlays.
    if (link_label.len > 0) {
        emitLinkPreviewToFrame(fb, grid, link_label.asSlice(), link_at_top, pane_w, pane_h, pane_rect, pane_clip_ix)?;
    }
    if (grid.overlay_kind == TermOverlayKind.Find) {
        emitFindPillToFrame(alloc, fb, grid, pane_w, pane_rect, pane_clip_ix)?;
    } else if (grid.overlay_kind == TermOverlayKind.SafePaste) {
        emitSafePasteToFrame(alloc, fb, grid, pane_w, pane_h, pane_rect, pane_clip_ix)?;
    }
    return stats;
}
