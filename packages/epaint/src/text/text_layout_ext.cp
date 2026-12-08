// packages/epaint/src/text/text_layout_ext.cp — Extended text layout utilities: line break analysis, elision, selection geometry, decoration meshes, cursor navigation & tab expansion (epaint::text::text_layout)
const std = @import("std");
import { Align, Pos2, pos2, Rect, Vec2, vec2 } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { Mesh, Vertex, WHITE_UV } from "../mesh.cp";
import { Stroke } from "../stroke.cp";
import { CCursor, LayoutCursor } from "./cursor.cp";
import { CharIndex } from "./index.cp";
import { Galley, PlacedRow, Row, Glyph } from "./galley.cp";
import { LayoutJob, LayoutSection, TextFormat } from "./layout_job.cp";
import { nextCodepoint, isWhitespace, isBreakingSpace, isCjk, isCjkBreakAllowed } from "./unicode.cp";

/// Kind of line-break opportunity in a UTF-8 text string.
pub enum BreakKind {
    /// Mandatory line break (e.g. `\n`).
    Mandatory,
    /// Allowed break after whitespace.
    Space,
    /// Allowed break after hyphen/dash or slash.
    Hyphen,
    /// Allowed break between CJK characters.
    Cjk,
}

/// A line-break opportunity at `byte_offset` / `char_offset`.
pub struct BreakOpportunity {
    byte_offset: usize = 0,
    char_offset: usize = 0,
    kind: BreakKind = .Space,
}

/// Find all line-break opportunities in `text` (simplified UAX #14 rules for ASCII, hyphens, slashes, CJK, and newlines).
pub fn findBreakOpportunities(
    alloc: std.mem.Allocator,
    text: []const u8,
): std.ArrayListUnmanaged(BreakOpportunity)! {
    let out: std.ArrayListUnmanaged(BreakOpportunity) = .empty;
    errdefer out.deinit(alloc);

    let byte_idx: usize = 0;
    let char_idx: usize = 0;
    let prev_cp: u21 = 0;

    while (byte_idx < text.len) {
        const start_b = byte_idx;
        const cp = nextCodepoint(text, &byte_idx) ?? break;
        char_idx += 1;

        if (cp == '\n') {
            try out.append(alloc, BreakOpportunity{
                byte_offset: byte_idx,
                char_offset: char_idx,
                kind: .Mandatory,
            });
        } else if (isBreakingSpace(cp)) {
            try out.append(alloc, BreakOpportunity{
                byte_offset: byte_idx,
                char_offset: char_idx,
                kind: .Space,
            });
        } else if (cp == '-' || cp == '/' || cp == 0x2013 || cp == 0x2014) {
            if (byte_idx < text.len) {
                try out.append(alloc, BreakOpportunity{
                    byte_offset: byte_idx,
                    char_offset: char_idx,
                    kind: .Hyphen,
                });
            }
        } else if (prev_cp != 0 && (isCjk(prev_cp) || isCjk(cp)) && isCjkBreakAllowed(cp)) {
            try out.append(alloc, BreakOpportunity{
                byte_offset: start_b,
                char_offset: char_idx - 1,
                kind: .Cjk,
            });
        }
        prev_cp = cp;
    }
    return out;
}

/// Strategy for truncating / eliding text that exceeds a maximum width.
pub enum ElideMode {
    /// Truncate at the end: `"hello world"` -> `"hello wo…"`.
    End,
    /// Truncate in the middle: `"hello world"` -> `"hel…rld"`.
    Middle,
    /// Truncate at the start: `"hello world"` -> `"…o world"`.
    Start,
}

/// Elide UTF-8 `text` to at most `max_chars` Unicode scalar values using `ellipsis` (e.g. `"..."` or `"…"`).
pub fn elideTextToChars(
    alloc: std.mem.Allocator,
    text: []const u8,
    max_chars: usize,
    mode: ElideMode,
    ellipsis: []const u8,
): []u8! {
    // Collect byte offsets of each codepoint boundary
    let offsets: std.ArrayListUnmanaged(usize) = .empty;
    defer offsets.deinit(alloc);
    let bi: usize = 0;
    try offsets.append(alloc, 0);
    while (bi < text.len) {
        if (nextCodepoint(text, &bi) == null) break;
        try offsets.append(alloc, bi);
    }
    const total_chars = offsets.items.len - 1;
    if (total_chars <= max_chars) {
        return try alloc.dupe(u8, text);
    }

    // Count ellipsis codepoints
    let ell_chars: usize = 0;
    let ebi: usize = 0;
    while (ebi < ellipsis.len) {
        if (nextCodepoint(ellipsis, &ebi) == null) break;
        ell_chars += 1;
    }

    if (max_chars <= ell_chars) {
        // Fit as many bytes of ellipsis as max_chars
        let cut: usize = 0;
        let cnt: usize = 0;
        while (cut < ellipsis.len && cnt < max_chars) {
            if (nextCodepoint(ellipsis, &cut) == null) break;
            cnt += 1;
        }
        return try alloc.dupe(u8, ellipsis[0..cut]);
    }

    const keep = max_chars - ell_chars;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    switch (mode) {
        .End => {
            const cut_b = offsets.items[keep];
            try out.appendSlice(alloc, text[0..cut_b]);
            try out.appendSlice(alloc, ellipsis);
        },
        .Start => {
            const start_c = total_chars - keep;
            const start_b = offsets.items[start_c];
            try out.appendSlice(alloc, ellipsis);
            try out.appendSlice(alloc, text[start_b..]);
        },
        .Middle => {
            const head_c = (keep + 1) / 2;
            const tail_c = keep - head_c;
            const head_b = offsets.items[head_c];
            const tail_b = offsets.items[total_chars - tail_c];
            try out.appendSlice(alloc, text[0..head_b]);
            try out.appendSlice(alloc, ellipsis);
            try out.appendSlice(alloc, text[tail_b..]);
        },
    }
    return try out.toOwnedSlice(alloc);
}

/// Summary metrics computed over a laid-out `Galley`.
pub struct TextMetricsSummary {
    row_count: usize = 0,
    glyph_count: usize = 0,
    min_row_width: f32 = 0.0,
    max_row_width: f32 = 0.0,
    avg_row_width: f32 = 0.0,
    total_height: f32 = 0.0,
    elided: bool = false,
}

/// Compute aggregate layout metrics over a `Galley`.
pub fn computeGalleyMetrics(galley: *const Galley): TextMetricsSummary {
    let summary = TextMetricsSummary{
        row_count: galley.rows.items.len,
        elided: galley.elided,
        total_height: galley.rect.height(),
    };
    if (galley.rows.items.len == 0) return summary;

    let min_w: f32 = std.math.inf(f32);
    let max_w: f32 = 0.0;
    let sum_w: f32 = 0.0;
    let total_glyphs: usize = 0;

    for (pr of galley.rows.items) {
        const w = pr.row.size.x;
        if (w < min_w) min_w = w;
        if (w > max_w) max_w = w;
        sum_w += w;
        total_glyphs += pr.row.glyphs.items.len;
    }

    summary.glyph_count = total_glyphs;
    summary.min_row_width = if (std.math.isFinite(min_w)) min_w else 0.0;
    summary.max_row_width = max_w;
    summary.avg_row_width = sum_w / f32(galley.rows.items.len);
    return summary;
}

/// Half-open character selection range `[start, end)` in a `Galley`.
pub struct TextSelectionRange {
    start: usize = 0,
    end: usize = 0,

    pub static fn ordered(a: usize, b: usize): TextSelectionRange {
        if (a <= b) return TextSelectionRange{ start: a, end: b };
        return TextSelectionRange{ start: b, end: a };
    }

    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }

    pub fn len(): usize {
        return if (_.end > _.start) _.end - _.start else 0;
    }
}

/// A highlighted selection rectangle belonging to a specific row of a `Galley`.
pub struct SelectionRect {
    row_index: usize = 0,
    rect: Rect = Rect.ZERO,
}

/// Compute per-row selection highlight rectangles for `sel` inside `galley`.
pub fn computeSelectionRects(
    alloc: std.mem.Allocator,
    galley: *const Galley,
    sel: TextSelectionRange,
): std.ArrayListUnmanaged(SelectionRect)! {
    let out: std.ArrayListUnmanaged(SelectionRect) = .empty;
    errdefer out.deinit(alloc);
    if (sel.isEmpty() || galley.rows.items.len == 0) return out;

    let row_char_start: usize = 0;
    for (row_idx of 0..galley.rows.items.len) {
        const pr = galley.rows.items[row_idx];
        const n_glyphs = pr.row.glyphs.items.len;
        const nl_add: usize = if (pr.ends_with_newline) 1 else 0;
        const row_char_end = row_char_start + n_glyphs + nl_add;

        if (sel.end > row_char_start && sel.start < row_char_end) {
            const local_start: usize = if (sel.start > row_char_start) sel.start - row_char_start else 0;
            const local_end: usize = @min(n_glyphs, if (sel.end > row_char_start) sel.end - row_char_start else 0);

            let x0: f32 = pr.pos.x;
            if (local_start < n_glyphs) {
                x0 = pr.pos.x + pr.row.glyphs.items[local_start].pos.x;
            } else if (n_glyphs > 0) {
                const last_g = pr.row.glyphs.items[n_glyphs - 1];
                x0 = pr.pos.x + last_g.pos.x + last_g.advance_width;
            }

            let x1: f32 = x0;
            if (local_end > 0 && local_end <= n_glyphs) {
                const end_g = pr.row.glyphs.items[local_end - 1];
                x1 = pr.pos.x + end_g.pos.x + end_g.advance_width;
            }
            // Extend highlight slightly for trailing newline selection
            if (pr.ends_with_newline && sel.end >= row_char_end) {
                x1 += @max(4.0, pr.row.size.y * 0.35);
            }

            if (x1 > x0) {
                const r = Rect.fromMinMax(
                    pos2(x0, pr.pos.y),
                    pos2(x1, pr.pos.y + pr.row.size.y),
                );
                try out.append(alloc, SelectionRect{ row_index: usize(row_idx), rect: r });
            }
        }
        row_char_start = row_char_end;
    }
    return out;
}

/// Emit a solid colored quad into `out` mesh for a rectangle (used for underlines, strikethroughs, and selections).
pub fn appendSolidRectQuad(alloc: std.mem.Allocator, out: *Mesh, rect: Rect, color: Color32): ! {
    if (rect.width() <= 0.0 || rect.height() <= 0.0 || color.eql(Color32.TRANSPARENT)) return;
    const base: u32 = u32(out.vertices.items.len);
    try out.addVertex(alloc, Vertex{ pos: rect.leftTop(), uv: WHITE_UV, color: color });
    try out.addVertex(alloc, Vertex{ pos: rect.rightTop(), uv: WHITE_UV, color: color });
    try out.addVertex(alloc, Vertex{ pos: rect.rightBottom(), uv: WHITE_UV, color: color });
    try out.addVertex(alloc, Vertex{ pos: rect.leftBottom(), uv: WHITE_UV, color: color });
    try out.addTriangle(alloc, base + 0, base + 1, base + 2);
    try out.addTriangle(alloc, base + 0, base + 2, base + 3);
}

/// Generate a `Mesh` containing all selection highlight quads for `sel` in `galley`.
pub fn generateSelectionMesh(
    alloc: std.mem.Allocator,
    galley: *const Galley,
    sel: TextSelectionRange,
    highlight_color: Color32,
): Mesh! {
    let mesh = Mesh.default();
    errdefer mesh.deinit(alloc);
    let rects = try computeSelectionRects(alloc, galley, sel);
    defer rects.deinit(alloc);
    for (sr of rects.items) {
        try appendSolidRectQuad(alloc, &mesh, sr.rect, highlight_color);
    }
    return mesh;
}

/// Generate a `Mesh` of underline or strikethrough bars across all rows of `galley`.
pub fn generateTextDecorationMesh(
    alloc: std.mem.Allocator,
    galley: *const Galley,
    stroke: Stroke,
    y_fraction: f32,
): Mesh! {
    let mesh = Mesh.default();
    errdefer mesh.deinit(alloc);
    if (stroke.isEmpty() || galley.rows.items.len == 0) return mesh;

    const frac = std.math.clamp(y_fraction, 0.0, 1.0);
    const half_h = 0.5 * stroke.width;

    for (pr of galley.rows.items) {
        if (pr.row.size.x <= 0.0) continue;
        const y = pr.pos.y + pr.row.size.y * frac;
        const r = Rect.fromMinMax(
            pos2(pr.pos.x, y - half_h),
            pos2(pr.pos.x + pr.row.size.x, y + half_h),
        );
        try appendSolidRectQuad(alloc, &mesh, r, stroke.color);
    }
    return mesh;
}

/// Classify a Unicode scalar value for word-boundary navigation (`0` = whitespace, `1` = word char, `2` = punctuation).
fn charWordClass(cp: u21): u8 {
    if (isWhitespace(cp)) return 0;
    if ((cp >= 'a' && cp <= 'z')
        || (cp >= 'A' && cp <= 'Z')
        || (cp >= '0' && cp <= '9')
        || cp == '_'
        || cp >= 0x80)
    {
        return 1;
    }
    return 2;
}

/// Extract all Unicode codepoints from `text` into a temporary array for index-based cursor navigation.
fn collectCodepoints(alloc: std.mem.Allocator, text: []const u8): std.ArrayListUnmanaged(u21)! {
    let cps: std.ArrayListUnmanaged(u21) = .empty;
    errdefer cps.deinit(alloc);
    let bi: usize = 0;
    while (bi < text.len) {
        const cp = nextCodepoint(text, &bi) ?? break;
        try cps.append(alloc, cp);
    }
    return cps;
}

/// Find the `[start, end)` character range of the word containing character index `char_idx`.
pub fn wordRangeAt(alloc: std.mem.Allocator, text: []const u8, char_idx_in: usize): TextSelectionRange! {
    let cps = try collectCodepoints(alloc, text);
    defer cps.deinit(alloc);
    const n = cps.items.len;
    if (n == 0) return TextSelectionRange{ start: 0, end: 0 };

    const idx = @min(char_idx_in, n - 1);
    const cls = charWordClass(cps.items[idx]);
    let start = idx;
    while (start > 0 && charWordClass(cps.items[start - 1]) == cls) {
        start -= 1;
    }
    let end = idx + 1;
    while (end < n && charWordClass(cps.items[end]) == cls) {
        end += 1;
    }
    return TextSelectionRange{ start: start, end: end };
}

/// Move a character cursor one word to the left in `text`.
pub fn moveCursorWordLeft(alloc: std.mem.Allocator, text: []const u8, char_idx_in: usize): usize! {
    let cps = try collectCodepoints(alloc, text);
    defer cps.deinit(alloc);
    let idx = @min(char_idx_in, cps.items.len);
    if (idx == 0) return 0;

    // Skip trailing whitespace
    while (idx > 0 && charWordClass(cps.items[idx - 1]) == 0) {
        idx -= 1;
    }
    if (idx == 0) return 0;
    const target_cls = charWordClass(cps.items[idx - 1]);
    while (idx > 0 && charWordClass(cps.items[idx - 1]) == target_cls) {
        idx -= 1;
    }
    return idx;
}

/// Move a character cursor one word to the right in `text`.
pub fn moveCursorWordRight(alloc: std.mem.Allocator, text: []const u8, char_idx_in: usize): usize! {
    let cps = try collectCodepoints(alloc, text);
    defer cps.deinit(alloc);
    const n = cps.items.len;
    let idx = @min(char_idx_in, n);
    if (idx >= n) return n;

    const start_cls = charWordClass(cps.items[idx]);
    while (idx < n && charWordClass(cps.items[idx]) == start_cls) {
        idx += 1;
    }
    while (idx < n && charWordClass(cps.items[idx]) == 0) {
        idx += 1;
    }
    return idx;
}

/// Find the `[start, end)` character range of the line (delimited by `\n`) containing `char_idx`.
pub fn lineRangeAt(alloc: std.mem.Allocator, text: []const u8, char_idx_in: usize): TextSelectionRange! {
    let cps = try collectCodepoints(alloc, text);
    defer cps.deinit(alloc);
    const n = cps.items.len;
    const idx = @min(char_idx_in, n);

    let start = idx;
    while (start > 0 && cps.items[start - 1] != '\n') {
        start -= 1;
    }
    let end = idx;
    while (end < n && cps.items[end] != '\n') {
        end += 1;
    }
    return TextSelectionRange{ start: start, end: end };
}

/// Configuration for expanding `\t` characters to space columns.
pub struct TabStopConfig {
    tab_width: usize = 4,
    fill_byte: u8 = ' ',

    pub static fn default(): TabStopConfig {
        return TabStopConfig{};
    }
}

/// Expand all `\t` characters in `text` to aligned columns using `cfg`.
pub fn expandTabsToColumns(alloc: std.mem.Allocator, text: []const u8, cfg: TabStopConfig): []u8! {
    const tw = @max(1, cfg.tab_width);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let col: usize = 0;
    for (b of text) {
        if (b == '\t') {
            const spaces = tw - (col % tw);
            for (sp_i of 0..spaces) {
                * = sp_i;
                try out.append(alloc, cfg.fill_byte);
            }
            col += spaces;
        } else if (b == '\n') {
            try out.append(alloc, '\n');
            col = 0;
        } else {
            try out.append(alloc, b);
            // Count only UTF-8 leading bytes toward column index
            if ((b & 0xC0) != 0x80) col += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Map a 2D logical point `pos` inside `galley` to the nearest `LayoutCursor` (row + column).
pub fn layoutCursorFromPos(galley: *const Galley, pos: Pos2): LayoutCursor {
    if (galley.rows.items.len == 0) {
        return LayoutCursor{ row: 0, column: CharIndex.ZERO };
    }
    // Find nearest row by vertical coordinate
    let best_row: usize = 0;
    let best_dy: f32 = std.math.inf(f32);
    for (r_idx of 0..galley.rows.items.len) {
        const pr = galley.rows.items[r_idx];
        const y0 = pr.pos.y;
        const y1 = pr.pos.y + pr.row.size.y;
        let dy: f32 = 0.0;
        if (pos.y < y0) dy = y0 - pos.y
        else if (pos.y > y1) dy = pos.y - y1;
        if (dy < best_dy) {
            best_dy = dy;
            best_row = usize(r_idx);
        }
    }

    const pr = galley.rows.items[best_row];
    const rel_x = pos.x - pr.pos.x;
    let col: usize = 0;
    for (i of 0..pr.row.glyphs.items.len) {
        const g = pr.row.glyphs.items[i];
        const mid_x = g.pos.x + 0.5 * g.advance_width;
        if (rel_x < mid_x) break;
        col = usize(i) + 1;
    }
    return LayoutCursor{ row: best_row, column: CharIndex.new(col) };
}

/// Compute the vertical caret rectangle for a `LayoutCursor` inside `galley`.
pub fn caretRectFromLayoutCursor(galley: *const Galley, cursor: LayoutCursor, caret_width: f32): Rect {
    if (galley.rows.items.len == 0) {
        return Rect.fromMinSize(Pos2.ZERO, vec2(caret_width, 14.0));
    }
    const row_idx = @min(cursor.row, galley.rows.items.len - 1);
    const pr = galley.rows.items[row_idx];
    const col = @min(cursor.column.value, pr.row.glyphs.items.len);

    let x = pr.pos.x;
    if (col < pr.row.glyphs.items.len) {
        x = pr.pos.x + pr.row.glyphs.items[col].pos.x;
    } else if (pr.row.glyphs.items.len > 0) {
        const last_g = pr.row.glyphs.items[pr.row.glyphs.items.len - 1];
        x = pr.pos.x + last_g.pos.x + last_g.advance_width;
    }
    return Rect.fromMinSize(pos2(x, pr.pos.y), vec2(@max(1.0, caret_width), @max(1.0, pr.row.size.y)));
}
