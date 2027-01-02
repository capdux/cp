// packages/epaint/src/text/galley.cp — Galley, PlacedRow, Row, RowVisuals, Glyph & cursor navigation (epaint::text::galley)
const std = @import("std");
import { OwnedBytes } from "cap:col";
import { OwnedList } from "../util.cp";

import {
    Pos2,
    pos2,
    Rect,
    Vec2,
    vec2,
    roundUiVec2,
    roundUiRect,
    floorUiF32,
    roundPosToPixels,
} from "../../../emath/src/index.cp";
import { Mesh } from "../mesh.cp";
import { UvRect } from "./glyph_atlas.cp";
import { CharIndex } from "./index.cp";
import { CCursor, LayoutCursor } from "./cursor.cp";
import { LayoutJob } from "./layout_job.cp";

/// Range of vertex indices `[start, end)` in a row mesh.
pub struct VertexRange {
    start: usize = 0,
    end: usize = 0,

    pub const ZERO: VertexRange = VertexRange{ start: 0, end: 0 };

    pub fn eq(other: VertexRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// A single laid-out character glyph within a `Row`.
pub struct Glyph {
    /// Unicode codepoint this glyph represents.
    chr: u21 = 0,
    /// Baseline position relative to the row.
    pos: Pos2 = Pos2.ZERO,
    /// Logical advance width of the glyph.
    advance_width: f32 = 0.0,
    /// Effective line height (may be overridden by `TextFormat.line_height`).
    line_height: f32 = 0.0,
    /// Ascent of the font.
    font_ascent: f32 = 0.0,
    /// Row/line height of the font.
    font_height: f32 = 0.0,
    /// Ascent of the specific font face.
    font_face_ascent: f32 = 0.0,
    /// Row/line height of the specific font face.
    font_face_height: f32 = 0.0,
    /// Position and size in the font texture atlas (texel coordinates).
    uv_rect: UvRect = UvRect.ZERO,
    /// Whether this glyph carries its own color (e.g. color emoji).
    is_color: bool = false,
    /// Section index into `LayoutJob.sections` during layout.
    section_index: u32 = 0,
    /// First vertex index in `RowVisuals.mesh`.
    first_vertex: u32 = 0,

    pub fn size(): Vec2 {
        return Vec2.new(_.advance_width, _.line_height);
    }

    pub fn maxX(): f32 {
        return _.pos.x + _.advance_width;
    }

    /// Logical rectangle of this glyph (same Y range for all chars in a `TextFormat`).
    pub fn logicalRect(): Rect {
        return Rect.fromMinSize(_.pos.subVec(vec2(0.0, _.font_ascent)), _.size());
    }

    /// Rectangle of the font around this glyph, ignoring `TextFormat.line_height`.
    pub fn fontRect(): Rect {
        return Rect.fromMinSize(
            _.pos.subVec(vec2(0.0, _.font_ascent)),
            vec2(_.advance_width, _.font_height),
        );
    }

    pub fn eq(other: Glyph): bool {
        return _.chr == other.chr
            && _.pos.eq(other.pos)
            && _.advance_width == other.advance_width
            && _.line_height == other.line_height
            && _.font_ascent == other.font_ascent
            && _.font_height == other.font_height
            && _.uv_rect.eq(other.uv_rect)
            && _.is_color == other.is_color
            && _.first_vertex == other.first_vertex;
    }
}

/// The tessellated mesh output of a single row.
pub struct RowVisuals {
    /// Tessellated text using non-normalized texel UV coordinates.
    mesh: Mesh = Mesh.default(),
    /// Tight bounds of the mesh (excluding leading/trailing whitespace).
    mesh_bounds: Rect = Rect.NOTHING,
    /// Number of triangle indices added before the first glyph triangle.
    glyph_index_start: usize = 0,
    /// Range of vertices in `mesh` that belong to glyphs (between background and underlines).
    glyph_vertex_range: VertexRange = VertexRange.ZERO,

    pub static fn default(): RowVisuals {
        return RowVisuals{
            mesh: Mesh.default(),
            mesh_bounds: Rect.NOTHING,
            glyph_index_start: 0,
            glyph_vertex_range: VertexRange.ZERO,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.mesh.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): RowVisuals! {
        return RowVisuals{
            mesh: _.mesh.clone(alloc)?,
            mesh_bounds: _.mesh_bounds,
            glyph_index_start: _.glyph_index_start,
            glyph_vertex_range: _.glyph_vertex_range,
        };
    }
}

/// An unpositioned row of laid-out glyphs and its rendered visuals.
pub struct Row {
    section_index_at_start: u32 = 0,
    /// One glyph per character on this row.
    glyphs: OwnedList<Glyph> = OwnedList<Glyph>.init(),
    /// Logical size based on font heights (includes leading and trailing whitespace).
    size: Vec2 = Vec2.ZERO,
    /// Tessellated row mesh.
    visuals: RowVisuals = RowVisuals.default(),

    pub static fn default(): Row {
        return Row{
            section_index_at_start: 0,
            glyphs: OwnedList<Glyph>.init(),
            size: Vec2.ZERO,
            visuals: RowVisuals.default(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.glyphs.deinit(alloc);
        _.visuals.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): Row! {
        let glyphs_copy = OwnedList<Glyph>.init();
        errdefer glyphs_copy.deinit(alloc);
        glyphs_copy.appendSlice(alloc, _.glyphs.items)?;
        const vis_copy = _.visuals.clone(alloc)?;
        return Row{
            section_index_at_start: _.section_index_at_start,
            glyphs: glyphs_copy,
            size: _.size,
            visuals: vis_copy,
        };
    }

    /// Reconstruct the UTF-8 text on this row (excluding any implicit trailing `\n`).
    pub fn text(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        let buf: [4]u8 = undefined;
        for (g of _.glyphs.items) {
            const n = std.unicode.utf8Encode(g.chr, &buf) catch 0;
            if (n > 0) {
                out.appendSlice(buf[0..n])?;
            }
        }
        return out.toOwnedSlice();
    }

    /// Character count excluding any implicit trailing `\n`.
    pub fn charCountExcludingNewline(): CharIndex {
        return CharIndex.new(_.glyphs.items.len);
    }

    /// Closest character boundary at row-relative `desired_x`.
    pub fn charAt(desired_x: f32): CharIndex {
        for (i of 0.._.glyphs.items.len) {
            if (desired_x < _.glyphs.items[i].logicalRect().center().x) {
                return CharIndex.new(i);
            }
        }
        return _.charCountExcludingNewline();
    }

    /// Row-relative X offset for a given character column.
    pub fn xOffset(column: CharIndex): f32 {
        if (column.value < _.glyphs.items.len) {
            return _.glyphs.items[column.value].pos.x;
        }
        return _.size.x;
    }

    pub fn height(): f32 {
        return _.size.y;
    }
}

/// A positioned row inside a `Galley`.
pub struct PlacedRow {
    /// Position of this row relative to the galley (pixel-snapped).
    pos: Pos2 = Pos2.ZERO,
    /// Underlying unpositioned row.
    row: Row = Row.default(),
    /// True if this row ends with a paragraph-breaking `\n` (omitted from `row.glyphs`).
    ends_with_newline: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.row.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): PlacedRow! {
        return PlacedRow{
            pos: _.pos,
            row: _.row.clone(alloc)?,
            ends_with_newline: _.ends_with_newline,
        };
    }

    /// Logical bounding rectangle including leading space.
    pub fn rect(): Rect {
        return Rect.fromMinSize(_.pos, _.row.size);
    }

    /// Logical bounding rectangle excluding leading space.
    pub fn rectWithoutLeadingSpace(): Rect {
        const first_x: f32 = if (_.row.glyphs.items.len > 0) _.row.glyphs.items[0].pos.x else 0.0;
        const x = _.pos.x + first_x;
        const right = _.pos.x + _.row.size.x;
        return Rect.fromMinMax(pos2(x, _.pos.y), pos2(right, _.pos.y + _.row.size.y));
    }

    pub fn minY(): f32 {
        return _.pos.y;
    }

    pub fn maxY(): f32 {
        return _.pos.y + _.row.size.y;
    }

    pub fn charCountExcludingNewline(): CharIndex {
        return _.row.charCountExcludingNewline();
    }

    pub fn charCountIncludingNewline(): CharIndex {
        const extra: usize = if (_.ends_with_newline) 1 else 0;
        return CharIndex.new(_.row.glyphs.items.len + extra);
    }
}

/// Return value for vertical cursor movement (`cursorUpOneRow` / `cursorDownOneRow`).
pub struct CursorMoveResult {
    cursor: CCursor,
    h_pos: f32?,
}

/// Laid-out text ready for painting and interactive cursor/selection hit-testing.
pub struct Galley {
    /// Original layout job.
    job: LayoutJob = LayoutJob.default(),
    /// Rows of text from top to bottom.
    rows: OwnedList<PlacedRow> = OwnedList<PlacedRow>.init(),
    /// True if text was truncated due to `TextWrapping.max_rows`.
    elided: bool = false,
    /// Bounding rectangle (`rect.top() == 0.0`).
    rect: Rect = Rect.ZERO,
    /// Tight bounding box around all row meshes (used for culling).
    mesh_bounds: Rect = Rect.NOTHING,
    /// Total vertices across all row meshes.
    num_vertices: usize = 0,
    /// Total indices across all row meshes.
    num_indices: usize = 0,
    /// DPI scale factor used when laying out this galley.
    pixels_per_point: f32 = 1.0,
    /// Size a non-wrapped, non-truncated version of the text would have.
    intrinsic_size: Vec2 = Vec2.ZERO,

    pub static fn default(): Galley {
        return Galley{
            job: LayoutJob.default(),
            rows: OwnedList<PlacedRow>.init(),
            elided: false,
            rect: Rect.ZERO,
            mesh_bounds: Rect.NOTHING,
            num_vertices: 0,
            num_indices: 0,
            pixels_per_point: 1.0,
            intrinsic_size: Vec2.ZERO,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.job.deinit(alloc);
        for (*r of _.rows.items) {
            r.deinit(alloc);
        }
        _.rows.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): Galley! {
        let out = Galley{
            job: _.job.clone(alloc)?,
            rows: OwnedList<PlacedRow>.init(),
            elided: _.elided,
            rect: _.rect,
            mesh_bounds: _.mesh_bounds,
            num_vertices: _.num_vertices,
            num_indices: _.num_indices,
            pixels_per_point: _.pixels_per_point,
            intrinsic_size: _.intrinsic_size,
        };
        errdefer out.deinit(alloc);
        out.rows.ensureTotalCapacity(alloc, _.rows.items.len)?;
        for (r of _.rows.items) {
            out.rows.appendAssumeCapacity(r.clone(alloc)?);
        }
        return out;
    }

    pub fn isEmpty(): bool {
        return _.job.isEmpty();
    }

    pub fn text(): []const u8 {
        return _.job.textSlice();
    }

    pub fn size(): Vec2 {
        return _.rect.size();
    }

    pub fn getIntrinsicSize(): Vec2 {
        if (_.job.round_output_to_gui) {
            return roundUiVec2(_.intrinsic_size);
        }
        return _.intrinsic_size;
    }

    /// Round galley dimensions to `GUI_ROUNDING` to prevent layout jitter.
    pub fn roundOutputToGui(*_) {
        for (*pr of _.rows.items) {
            pr.row.size = roundUiVec2(pr.row.size);
        }
        const did_exceed = _.rect.width() > _.job.wrap.max_width + 1.0;
        _.rect = roundUiRect(_.rect);
        if (!did_exceed) {
            _.rect.max.x = floorUiF32(@min(_.rect.max.x, _.rect.min.x + _.job.wrap.max_width));
        }
    }

    /// Concatenate multiple paragraph galleys vertically into a single `Galley`.
    pub static fn concat(alloc: std.mem.Allocator, job: LayoutJob, galleys: []const Galley, pixels_per_point: f32): Galley! {
        let merged = Galley{
            job: job,
            rows: OwnedList<PlacedRow>.init(),
            elided: false,
            rect: Rect.ZERO,
            mesh_bounds: Rect.NOTHING,
            num_vertices: 0,
            num_indices: 0,
            pixels_per_point: pixels_per_point,
            intrinsic_size: Vec2.ZERO,
        };
        errdefer merged.deinit(alloc);

        for (i of 0..galleys.len) {
            const g = galleys[i];
            const current_y_offset = merged.rect.height();
            const is_last_galley = (i + 1 == galleys.len);

            for (row_idx of 0..g.rows.items.len) {
                const pr = g.rows.items[row_idx];
                const new_pos = roundPosToPixels(
                    pr.pos.addVec(vec2(0.0, current_y_offset)),
                    pixels_per_point,
                );
                merged.mesh_bounds = merged.mesh_bounds.unionWith(
                    pr.row.visuals.mesh_bounds.translate(new_pos.toVec2()),
                );
                merged.rect = merged.rect.unionWith(Rect.fromMinSize(new_pos, pr.row.size));

                const is_last_row = (row_idx + 1 == g.rows.items.len);
                const ewn = pr.ends_with_newline || (!is_last_galley && is_last_row);
                merged.rows.append(alloc, PlacedRow{
                    pos: new_pos,
                    row: pr.row.clone(alloc)?,
                    ends_with_newline: ewn,
                })?;
            }

            merged.num_vertices += g.num_vertices;
            merged.num_indices += g.num_indices;
            if (g.elided) merged.elided = true;
            merged.intrinsic_size.x = @max(merged.intrinsic_size.x, g.intrinsic_size.x);
            merged.intrinsic_size.y += g.intrinsic_size.y;
        }

        if (merged.job.round_output_to_gui) {
            merged.roundOutputToGui();
        }
        return merged;
    }

    // ------------------------------------------------------------------------
    // Physical positions & hit testing
    // ------------------------------------------------------------------------

    fn endPos(): Rect {
        if (_.rows.items.len > 0) {
            const last = _.rows.items[_.rows.items.len - 1];
            const x = last.rect().right();
            return Rect.fromMinMax(pos2(x, last.minY()), pos2(x, last.maxY()));
        }
        return Rect.ZERO;
    }

    /// Return a 0-width cursor `Rect` for a `LayoutCursor`.
    pub fn posFromLayoutCursor(layout_cursor: LayoutCursor): Rect {
        if (layout_cursor.row >= _.rows.items.len) {
            return _.endPos();
        }
        const pr = _.rows.items[layout_cursor.row];
        const x = pr.row.xOffset(layout_cursor.column) + pr.pos.x;
        return Rect.fromMinMax(pos2(x, pr.minY()), pos2(x, pr.maxY()));
    }

    /// Return a 0-width cursor `Rect` for a `CCursor`.
    pub fn posFromCursor(cursor: CCursor): Rect {
        return _.posFromLayoutCursor(_.layoutFromCursor(cursor));
    }

    /// Find the closest `CCursor` for a point `pos` in galley-local coordinates.
    pub fn cursorFromPos(pos: Vec2): CCursor {
        const VMARGIN: f32 = 5.0;
        if (_.rows.items.len > 0 && pos.y < _.rows.items[0].minY() - VMARGIN) {
            return _.begin();
        }
        if (_.rows.items.len > 0 && _.rows.items[_.rows.items.len - 1].maxY() + VMARGIN < pos.y) {
            return _.end();
        }

        let best_y_dist: f32 = std.math.inf(f32);
        let cursor = CCursor.default();
        let ccursor_index = CharIndex.ZERO;

        for (pr of _.rows.items) {
            const min_y = pr.minY();
            const max_y = pr.maxY();
            const is_within = (min_y <= pos.y && pos.y <= max_y);
            const y_dist = @min(@abs(min_y - pos.y), @abs(max_y - pos.y));
            if (is_within || y_dist < best_y_dist) {
                best_y_dist = y_dist;
                const column = pr.row.charAt(pos.x - pr.pos.x);
                const prefer_next = column.value < pr.charCountExcludingNewline().value;
                cursor = CCursor{
                    index: ccursor_index.add(column),
                    prefer_next_row: prefer_next,
                };
                if (is_within) {
                    return cursor;
                }
            }
            ccursor_index.addAssign(pr.charCountIncludingNewline());
        }
        return cursor;
    }

    // ------------------------------------------------------------------------
    // Cursor positions & conversions
    // ------------------------------------------------------------------------

    pub fn begin(): CCursor {
        return CCursor.default();
    }

    pub fn end(): CCursor {
        if (_.rows.items.len == 0) {
            return CCursor.default();
        }
        let ccursor = CCursor{
            index: CharIndex.ZERO,
            prefer_next_row: true,
        };
        for (pr of _.rows.items) {
            ccursor.index.addAssign(pr.charCountIncludingNewline());
        }
        return ccursor;
    }

    pub fn layoutFromCursor(cursor: CCursor): LayoutCursor {
        let idx = CharIndex.ZERO;
        for (row_nr of 0.._.rows.items.len) {
            const pr = _.rows.items[row_nr];
            const row_chars = pr.charCountExcludingNewline();
            if (idx.value <= cursor.index.value && cursor.index.value <= idx.value + row_chars.value) {
                const column = CharIndex.new(cursor.index.value - idx.value);
                const select_next = cursor.prefer_next_row
                    && !pr.ends_with_newline
                    && column.value >= row_chars.value;
                if (!select_next) {
                    return LayoutCursor{ row: row_nr, column: column };
                }
            }
            idx.addAssign(pr.charCountIncludingNewline());
        }
        if (_.rows.items.len > 0) {
            const last_idx = _.rows.items.len - 1;
            return LayoutCursor{
                row: last_idx,
                column: _.rows.items[last_idx].charCountIncludingNewline(),
            };
        }
        return LayoutCursor.default();
    }

    pub fn cursorFromLayout(layout_cursor: LayoutCursor): CCursor {
        if (layout_cursor.row >= _.rows.items.len) {
            return _.end();
        }
        const prefer_next = layout_cursor.column.value < _.rows.items[layout_cursor.row].charCountExcludingNewline().value;
        let out = CCursor{
            index: CharIndex.ZERO,
            prefer_next_row: prefer_next,
        };
        for (row_nr of 0.._.rows.items.len) {
            const pr = _.rows.items[row_nr];
            if (row_nr == layout_cursor.row) {
                const col = @min(layout_cursor.column.value, pr.charCountExcludingNewline().value);
                out.index.addAssignUsize(col);
                return out;
            }
            out.index.addAssign(pr.charCountIncludingNewline());
        }
        return out;
    }

    pub fn cursorLeftOneCharacter(cursor: CCursor): CCursor {
        if (cursor.index.value == 0) {
            return CCursor.default();
        }
        return CCursor{
            index: cursor.index.subUsize(1),
            prefer_next_row: true,
        };
    }

    pub fn cursorRightOneCharacter(cursor: CCursor): CCursor {
        const max_idx = _.end().index.value;
        const next_idx = @min(cursor.index.value + 1, max_idx);
        return CCursor{
            index: CharIndex.new(next_idx),
            prefer_next_row: true,
        };
    }

    pub fn clampCursor(cursor: CCursor): CCursor {
        return _.cursorFromLayout(_.layoutFromCursor(cursor));
    }

    pub fn cursorUpOneRow(cursor: CCursor, h_pos_in: f32?): CursorMoveResult {
        const lc = _.layoutFromCursor(cursor);
        const h_pos = h_pos_in ?? _.posFromLayoutCursor(lc).center().x;
        if (lc.row == 0) {
            return CursorMoveResult{ cursor: CCursor.default(), h_pos: null };
        }
        const new_row = lc.row - 1;
        const col = _.rows.items[new_row].row.charAt(h_pos - _.rows.items[new_row].pos.x);
        return CursorMoveResult{
            cursor: _.cursorFromLayout(LayoutCursor{ row: new_row, column: col }),
            h_pos: h_pos,
        };
    }

    pub fn cursorDownOneRow(cursor: CCursor, h_pos_in: f32?): CursorMoveResult {
        const lc = _.layoutFromCursor(cursor);
        const h_pos = h_pos_in ?? _.posFromLayoutCursor(lc).center().x;
        if (lc.row + 1 < _.rows.items.len) {
            const new_row = lc.row + 1;
            const col = _.rows.items[new_row].row.charAt(h_pos - _.rows.items[new_row].pos.x);
            return CursorMoveResult{
                cursor: _.cursorFromLayout(LayoutCursor{ row: new_row, column: col }),
                h_pos: h_pos,
            };
        }
        return CursorMoveResult{ cursor: _.end(), h_pos: null };
    }

    pub fn cursorBeginOfRow(cursor: CCursor): CCursor {
        const lc = _.layoutFromCursor(cursor);
        return _.cursorFromLayout(LayoutCursor{ row: lc.row, column: CharIndex.ZERO });
    }

    pub fn cursorEndOfRow(cursor: CCursor): CCursor {
        const lc = _.layoutFromCursor(cursor);
        if (lc.row >= _.rows.items.len) return _.end();
        return _.cursorFromLayout(LayoutCursor{
            row: lc.row,
            column: _.rows.items[lc.row].charCountExcludingNewline(),
        });
    }

    pub fn cursorBeginOfParagraph(cursor: CCursor): CCursor {
        let lc = _.layoutFromCursor(cursor);
        lc.column = CharIndex.ZERO;
        while (lc.row > 0) {
            if (_.rows.items[lc.row - 1].ends_with_newline) break;
            lc.row -= 1;
        }
        return _.cursorFromLayout(lc);
    }

    pub fn cursorEndOfParagraph(cursor: CCursor): CCursor {
        let lc = _.layoutFromCursor(cursor);
        if (_.rows.items.len == 0) return _.end();
        while (lc.row < _.rows.items.len) {
            const pr = _.rows.items[lc.row];
            if (pr.ends_with_newline || lc.row + 1 == _.rows.items.len) {
                lc.column = pr.charCountExcludingNewline();
                break;
            }
            lc.row += 1;
        }
        return _.cursorFromLayout(lc);
    }
}
