// packages/epaint/src/text/text_layout.cp — Full rich-text layout engine: paragraphs, wrapping, alignment, justification, elision & mesh generation (epaint::text::text_layout)
const std = @import("std");
import { ManagedVec } from "cap:col";
import { OwnedList } from "../util.cp";

import {
    Align,
    Pos2,
    pos2,
    Rect,
    Vec2,
    vec2,
    roundUiF32,
    roundPosToPixels,
} from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { Mesh, Vertex, WHITE_UV } from "../mesh.cp";
import { FontsImpl } from "./fonts_impl.cp";
import { LayoutJob, LayoutSection, TextFormat } from "./layout_job.cp";
import { Galley, PlacedRow, Row, RowVisuals, Glyph, VertexRange } from "./galley.cp";
import { nextCodepoint, isBreakingSpace, isCjk, isCjkBreakAllowed, invisibleChar } from "./unicode.cp";

/// Internal laid-out paragraph representation before final vertical placement.
struct Paragraph {
    glyphs: OwnedList<Glyph> = OwnedList<Glyph>.init(),
    ends_with_newline: bool = false,
    start_section: u32 = 0,
    leading_space: f32 = 0.0,
    wrap_indent: f32 = 0.0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.glyphs.deinit(alloc);
    }
}

/// Lay out a `LayoutJob` into a `Galley` with full word-wrapping, CJK line breaking,
/// horizontal/vertical alignment, justification, elision, backgrounds, underlines, and strikethroughs.
pub fn layout(alloc: std.mem.Allocator, fonts: *FontsImpl, job_in: LayoutJob): Galley! {
    const ppp = fonts.getPixelsPerPoint();
    let galley = Galley{
        job: job_in,
        rows: OwnedList<PlacedRow>.init(),
        elided: false,
        rect: Rect.ZERO,
        mesh_bounds: Rect.NOTHING,
        num_vertices: 0,
        num_indices: 0,
        pixels_per_point: ppp,
        intrinsic_size: Vec2.ZERO,
    };
    errdefer galley.deinit(alloc);

    if (galley.job.wrap.max_rows == 0) {
        galley.elided = galley.job.text.items.len > 0;
        return galley;
    }

    // 1. Split job text/sections into paragraphs & shape glyphs.
    let paragraphs = ManagedVec<Paragraph>.init(alloc);
    defer {
        for (*p of paragraphs.items) p.deinit(alloc);
        paragraphs.deinit();
    }

    if (galley.job.sections.items.len == 0) {
        // Empty job -> single empty row with default font height.
        const default_h = fonts.rowHeight(alloc, TextFormat.default().font_id)?;
        let empty_row = Row.default();
        empty_row.size = vec2(0.0, @max(default_h, galley.job.first_row_min_height));
        galley.rows.append(alloc, PlacedRow{
            pos: Pos2.ZERO,
            row: empty_row,
            ends_with_newline: false,
        })?;
        galley.rect = Rect.fromMinSize(Pos2.ZERO, empty_row.size);
        galley.intrinsic_size = empty_row.size;
        return galley;
    }

    let current_para = Paragraph{
        glyphs: OwnedList<Glyph>.init(),
        ends_with_newline: false,
        start_section: 0,
        leading_space: galley.job.sections.items[0].leading_space,
        wrap_indent: galley.job.sections.items[0].wrap_indent,
    };
    errdefer current_para.deinit(alloc);

    for (sec_idx of 0..galley.job.sections.items.len) {
        const sec = galley.job.sections.items[sec_idx];
        const fmt = sec.format;
        const metrics = fonts.styledMetrics(alloc, fmt.font_id, fmt.coords)?;
        const font_h = metrics.row_height;
        const line_h = fmt.line_height ?? font_h;
        const sec_text = sec.byte_range.slice(galley.job.text.items);

        if (sec_idx > 0 && sec.leading_space > 0.0 && current_para.glyphs.items.len == 0) {
            current_para.leading_space += sec.leading_space;
        }

        let b_idx: usize = 0;
        while (cp := nextCodepoint(sec_text, &b_idx)) {
            if (cp == '\n' && galley.job.break_on_newline) {
                current_para.ends_with_newline = true;
                paragraphs.push(current_para)?;
                current_para = Paragraph{
                    glyphs: OwnedList<Glyph>.init(),
                    ends_with_newline: false,
                    start_section: u32(sec_idx),
                    leading_space: 0.0,
                    wrap_indent: sec.wrap_indent,
                };
                continue;
            }
            if (cp == '\r') {
                continue;
            }

            let adv = fonts.glyphWidth(alloc, fmt.font_id, cp)?;
            if (!invisibleChar(cp)) {
                adv += fmt.extra_letter_spacing;
            }

            const outline = fonts.allocateGlyph(alloc, fmt.font_id, fmt.coords, cp, 0.0)?;
            current_para.glyphs.append(alloc, Glyph{
                chr: cp,
                pos: Pos2.ZERO,
                advance_width: adv,
                line_height: line_h,
                font_ascent: metrics.ascent,
                font_height: font_h,
                font_face_ascent: metrics.ascent,
                font_face_height: font_h,
                uv_rect: outline.allocation.uv_rect,
                is_color: outline.allocation.is_color,
                section_index: u32(sec_idx),
                first_vertex: 0,
            })?;
        }
    }
    paragraphs.push(current_para)?;

    // 2. Wrap each paragraph into rows, apply alignment/justification/elision, and build row meshes.
    const max_width = galley.job.effectiveWrapWidth();
    const max_rows = galley.job.wrap.max_rows;
    let cursor_y: f32 = 0.0;

    for (p_idx of 0..paragraphs.items.len) {
        const para = paragraphs.items[p_idx];

        // Compute intrinsic (unwrapped) width and height of this paragraph.
        let para_intrinsic_w: f32 = para.leading_space;
        let para_intrinsic_h: f32 = 0.0;
        for (g of para.glyphs.items) {
            para_intrinsic_w += g.advance_width;
            if (g.line_height > para_intrinsic_h) para_intrinsic_h = g.line_height;
        }
        if (para_intrinsic_h == 0.0) {
            const sec_fmt = galley.job.sections.items[@min(usize(para.start_section), galley.job.sections.items.len - 1)].format;
            const m = fonts.styledMetrics(alloc, sec_fmt.font_id, sec_fmt.coords)?;
            para_intrinsic_h = sec_fmt.line_height ?? m.row_height;
        }
        galley.intrinsic_size.x = @max(galley.intrinsic_size.x, para_intrinsic_w);
        galley.intrinsic_size.y += para_intrinsic_h;

        // Wrap paragraph into row slices.
        let row_start: usize = 0;
        let is_first_row_in_para = true;

        while (true) {
            if (galley.rows.items.len >= max_rows) {
                galley.elided = true;
                break;
            }

            const indent: f32 = if (is_first_row_in_para)
                para.leading_space
            else if (galley.job.halign == .Min && !galley.job.justify)
                para.wrap_indent
            else
                0.0;

            const is_last_allowed_row = (galley.rows.items.len + 1 == max_rows);
            const split = findRowBreak(
                para.glyphs.items,
                row_start,
                indent,
                max_width,
                galley.job.wrap.break_anywhere,
            );
            let row_end = split.end_idx;
            const wrapped = (row_end < para.glyphs.items.len);

            let row = Row{
                section_index_at_start: para.start_section,
                glyphs: OwnedList<Glyph>.init(),
                size: Vec2.ZERO,
                visuals: RowVisuals.default(),
            };
            errdefer row.deinit(alloc);

            // Copy glyphs for this row.
            row.glyphs.appendSlice(alloc, para.glyphs.items[row_start..row_end])?;

            // Handle truncation/elision on the final allowed row if more content remains.
            const more_content_after = wrapped || (p_idx + 1 < paragraphs.items.len);
            if (is_last_allowed_row && more_content_after) {
                galley.elided = true;
                if (overflow_ch := galley.job.wrap.overflow_character) {
                    const last_sec = if (row.glyphs.items.len > 0)
                        row.glyphs.items[row.glyphs.items.len - 1].section_index
                    else
                        para.start_section;
                    const fmt = galley.job.sections.items[@min(usize(last_sec), galley.job.sections.items.len - 1)].format;
                    const ov_w = fonts.glyphWidth(alloc, fmt.font_id, overflow_ch)?;
                    const ov_metrics = fonts.styledMetrics(alloc, fmt.font_id, fmt.coords)?;
                    const ov_outline = fonts.allocateGlyph(alloc, fmt.font_id, fmt.coords, overflow_ch, 0.0)?;

                    // Trim trailing glyphs until the overflow character fits within `max_width`.
                    while (row.glyphs.items.len > 0) {
                        const cur_w = indent + sumGlyphWidths(row.glyphs.items);
                        if (cur_w + ov_w <= max_width) break;
                        * = row.glyphs.pop();
                    }

                    row.glyphs.append(alloc, Glyph{
                        chr: overflow_ch,
                        pos: Pos2.ZERO,
                        advance_width: ov_w,
                        line_height: fmt.line_height ?? ov_metrics.row_height,
                        font_ascent: ov_metrics.ascent,
                        font_height: ov_metrics.row_height,
                        font_face_ascent: ov_metrics.ascent,
                        font_face_height: ov_metrics.row_height,
                        uv_rect: ov_outline.allocation.uv_rect,
                        is_color: ov_outline.allocation.is_color,
                        section_index: last_sec,
                        first_vertex: 0,
                    })?;
                }
            }

            // Compute row height & baseline.
            let row_height: f32 = if (galley.rows.items.len == 0) galley.job.first_row_min_height else 0.0;
            let max_ascent: f32 = 0.0;
            for (g of row.glyphs.items) {
                if (g.line_height > row_height) row_height = g.line_height;
                if (g.font_ascent > max_ascent) max_ascent = g.font_ascent;
            }
            if (row_height == 0.0) {
                row_height = para_intrinsic_h;
            }

            // Position glyphs horizontally (with optional justification).
            let x: f32 = indent;
            let extra_space_per_gap: f32 = 0.0;
            if (galley.job.justify && wrapped && std.math.isFinite(max_width)) {
                const raw_w = indent + sumGlyphWidthsTrimmed(row.glyphs.items);
                const gap_count = countInternalSpaces(row.glyphs.items);
                if (gap_count > 0 && max_width > raw_w) {
                    extra_space_per_gap = (max_width - raw_w) / f32(gap_count);
                }
            }

            for (*g of row.glyphs.items) {
                const extra_y = computeGlyphValignOffset(galley.job.sections.items[@min(usize(g.section_index), galley.job.sections.items.len - 1)].format, row_height, g.line_height, g.font_height);
                g.pos = pos2(x, extra_y + g.font_ascent);
                x += g.advance_width;
                if (extra_space_per_gap > 0.0 && isBreakingSpace(g.chr)) {
                    x += extra_space_per_gap;
                }
            }

            row.size = vec2(x, row_height);

            // Build tessellated RowVisuals mesh (backgrounds -> glyph quads -> underline/strikethrough).
            buildRowMesh(alloc, &row, galley.job.sections.items)?;

            // Compute horizontal alignment offset for PlacedRow.
            const align_w: f32 = if (galley.job.keep_trailing_whitespace)
                row.size.x
            else
                indent + sumGlyphWidthsTrimmed(row.glyphs.items);

            let row_x: f32 = 0.0;
            switch (galley.job.halign) {
                .Min => row_x = 0.0,
                .Center => row_x = -0.5 * align_w,
                .Max => row_x = -align_w,
            }

            const placed_pos = roundPosToPixels(pos2(row_x, cursor_y), ppp);
            const row_ends_nl = !wrapped && para.ends_with_newline && !galley.elided;

            galley.num_vertices += row.visuals.mesh.vertices.items.len;
            galley.num_indices += row.visuals.mesh.indices.items.len;
            if (!row.visuals.mesh_bounds.isNegative()) {
                galley.mesh_bounds = galley.mesh_bounds.unionWith(
                    row.visuals.mesh_bounds.translate(placed_pos.toVec2()),
                );
            }
            const placed_rect = Rect.fromMinSize(placed_pos, row.size);
            if (galley.rows.items.len == 0) {
                galley.rect = placed_rect;
            } else {
                galley.rect = galley.rect.unionWith(placed_rect);
            }

            galley.rows.append(alloc, PlacedRow{
                pos: placed_pos,
                row: row,
                ends_with_newline: row_ends_nl,
            })?;

            cursor_y += row_height;
            is_first_row_in_para = false;
            row_start = row_end;

            if (!wrapped || galley.elided) {
                break;
            }
        }

        if (galley.elided) break;
    }

    if (galley.job.round_output_to_gui) {
        galley.roundOutputToGui();
    }
    return galley;
}

struct RowBreak {
    end_idx: usize,
}

fn findRowBreak(glyphs: []const Glyph, start: usize, indent: f32, max_width: f32, break_anywhere: bool): RowBreak {
    if (start >= glyphs.len) {
        return RowBreak{ end_idx: start };
    }
    if (!std.math.isFinite(max_width)) {
        return RowBreak{ end_idx: glyphs.len };
    }

    let x: f32 = indent;
    let last_break_idx: usize? = null;
    let i: usize = start;

    while (i < glyphs.len) : (i += 1) {
        const g = glyphs[i];
        const next_x = x + g.advance_width;

        if (i > start && next_x > max_width && !isBreakingSpace(g.chr)) {
            if (!break_anywhere) {
                if (brk := last_break_idx) {
                    return RowBreak{ end_idx: brk };
                }
            }
            return RowBreak{ end_idx: i };
        }

        x = next_x;

        if (isBreakingSpace(g.chr)) {
            last_break_idx = i + 1;
        } else if (i + 1 < glyphs.len && isCjk(g.chr) && isCjkBreakAllowed(glyphs[i + 1].chr)) {
            last_break_idx = i + 1;
        }
    }

    return RowBreak{ end_idx: glyphs.len };
}

fn sumGlyphWidths(glyphs: []const Glyph): f32 {
    let w: f32 = 0.0;
    for (g of glyphs) w += g.advance_width;
    return w;
}

fn sumGlyphWidthsTrimmed(glyphs: []const Glyph): f32 {
    let end = glyphs.len;
    while (end > 0 && isBreakingSpace(glyphs[end - 1].chr)) {
        end -= 1;
    }
    let w: f32 = 0.0;
    for (i of 0..end) w += glyphs[i].advance_width;
    return w;
}

fn countInternalSpaces(glyphs: []const Glyph): usize {
    let end = glyphs.len;
    while (end > 0 && isBreakingSpace(glyphs[end - 1].chr)) {
        end -= 1;
    }
    let count: usize = 0;
    for (i of 0..end) {
        if (isBreakingSpace(glyphs[i].chr)) count += 1;
    }
    return count;
}

fn computeGlyphValignOffset(fmt: TextFormat, row_height: f32, line_height: f32, font_height: f32): f32 {
    const line_extra = @max(0.0, line_height - font_height) * 0.5;
    const row_diff = @max(0.0, row_height - line_height);
    switch (fmt.valign) {
        .Min => return line_extra,
        .Center => return line_extra + 0.5 * row_diff,
        .Max => return line_extra + row_diff,
    }
}

/// Build the tessellated `RowVisuals` mesh for a positioned `Row`.
fn buildRowMesh(alloc: std.mem.Allocator, row: *Row, sections: []const LayoutSection): ! {
    let mesh = Mesh.default();
    errdefer mesh.deinit(alloc);
    let bounds = Rect.NOTHING;

    // Pass 1: Section background fills.
    let i: usize = 0;
    while (i < row.glyphs.items.len) {
        const sec_idx = row.glyphs.items[i].section_index;
        let run_end = i + 1;
        while (run_end < row.glyphs.items.len && row.glyphs.items[run_end].section_index == sec_idx) {
            run_end += 1;
        }
        const fmt = sections[@min(usize(sec_idx), sections.len - 1)].format;
        if (!fmt.background.eql(Color32.TRANSPARENT)) {
            const first_g = row.glyphs.items[i];
            const last_g = row.glyphs.items[run_end - 1];
            const bg_rect = Rect.fromMinMax(
                pos2(first_g.pos.x, first_g.pos.y - first_g.font_ascent),
                pos2(last_g.maxX(), first_g.pos.y - first_g.font_ascent + first_g.font_height),
            ).expand(fmt.expand_bg);
            mesh.addColoredRect(alloc, bg_rect, fmt.background)?;
            bounds = bounds.unionWith(bg_rect);
        }
        i = run_end;
    }

    const glyph_index_start = mesh.indices.items.len;
    const glyph_vertex_start = mesh.vertices.items.len;

    // Pass 2: Glyph quads (non-normalized texel UVs, normalized during tessellation).
    for (*g of row.glyphs.items) {
        g.first_vertex = u32(mesh.vertices.items.len);
        if (g.uv_rect.isNothing()) continue;

        const fmt = sections[@min(usize(g.section_index), sections.len - 1)].format;
        const color = if (g.is_color) Color32.WHITE else fmt.color;
        const top_left = g.pos.addVec(vec2(g.uv_rect.offset.x, g.uv_rect.offset.y - g.font_ascent));
        const quad_rect = Rect.fromMinSize(top_left, g.uv_rect.size);
        const uv_rect = Rect.fromMinMax(
            pos2(@as(f32, @floatFromInt(g.uv_rect.min[0])), @as(f32, @floatFromInt(g.uv_rect.min[1]))),
            pos2(@as(f32, @floatFromInt(g.uv_rect.max[0])), @as(f32, @floatFromInt(g.uv_rect.max[1]))),
        );

        if (fmt.italics) {
            const slant = 0.2 * quad_rect.height();
            const idx = u32(mesh.vertices.items.len);
            mesh.addTriangle(alloc, idx + 0, idx + 1, idx + 2)?;
            mesh.addTriangle(alloc, idx + 2, idx + 1, idx + 3)?;
            mesh.addVertex(alloc, Vertex{ pos: quad_rect.leftTop().addVec(vec2(slant, 0.0)), uv: uv_rect.leftTop(), color: color })?;
            mesh.addVertex(alloc, Vertex{ pos: quad_rect.rightTop().addVec(vec2(slant, 0.0)), uv: uv_rect.rightTop(), color: color })?;
            mesh.addVertex(alloc, Vertex{ pos: quad_rect.leftBottom(), uv: uv_rect.leftBottom(), color: color })?;
            mesh.addVertex(alloc, Vertex{ pos: quad_rect.rightBottom(), uv: uv_rect.rightBottom(), color: color })?;
        } else {
            mesh.addRectWithUv(alloc, quad_rect, uv_rect, color)?;
        }
        bounds = bounds.unionWith(quad_rect);
    }

    const glyph_vertex_end = mesh.vertices.items.len;

    // Pass 3: Underlines & strikethroughs.
    i = 0;
    while (i < row.glyphs.items.len) {
        const sec_idx = row.glyphs.items[i].section_index;
        let run_end = i + 1;
        while (run_end < row.glyphs.items.len && row.glyphs.items[run_end].section_index == sec_idx) {
            run_end += 1;
        }
        const fmt = sections[@min(usize(sec_idx), sections.len - 1)].format;
        const first_g = row.glyphs.items[i];
        const last_g = row.glyphs.items[run_end - 1];

        if (!fmt.underline.isEmpty()) {
            const y = first_g.pos.y + 1.0;
            const u_rect = Rect.fromMinMax(
                pos2(first_g.pos.x, y),
                pos2(last_g.maxX(), y + fmt.underline.width),
            );
            mesh.addColoredRect(alloc, u_rect, fmt.underline.color)?;
            bounds = bounds.unionWith(u_rect);
        }
        if (!fmt.strikethrough.isEmpty()) {
            const y = first_g.pos.y - first_g.font_ascent * 0.4;
            const s_rect = Rect.fromMinMax(
                pos2(first_g.pos.x, y - 0.5 * fmt.strikethrough.width),
                pos2(last_g.maxX(), y + 0.5 * fmt.strikethrough.width),
            );
            mesh.addColoredRect(alloc, s_rect, fmt.strikethrough.color)?;
            bounds = bounds.unionWith(s_rect);
        }
        i = run_end;
    }

    row.visuals = RowVisuals{
        mesh: mesh,
        mesh_bounds: bounds,
        glyph_index_start: glyph_index_start,
        glyph_vertex_range: VertexRange{ start: glyph_vertex_start, end: glyph_vertex_end },
    };
}
