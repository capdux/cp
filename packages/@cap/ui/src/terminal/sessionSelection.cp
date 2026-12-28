// Origin: Ported from _ref/blood/pkg/ui/terminal/session.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Terminal selection (Char / Word / Line / Block), plain-text & sanitized HTML copy extraction
// across soft-wrapped logical lines, streaming scrollback search, and logical-line mapping for links.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { encodeUtf8 } from "cap:unicode";
import {
    ATTR_BOLD, ATTR_DIM, ATTR_ITALIC, ATTR_REVERSE, ATTR_STRIKE, ATTR_UNDERCURL, ATTR_UNDERLINE,
} from "../tokens/index.cp";
import { Rgb, TermPalette } from "./theme.cp";
import { LogicalLineMap } from "./links.cp";
import { GraphemePool, ScreenBuffer, TermCell, VtTerminal } from "./sessionState.cp";

// ============================================================================
// Selection Geometry (Char, Word, Line, Block)
// ============================================================================

/// Absolute coordinate anchored by scrollback-stable `abs_row` (`evicted_rows + index`) and `col`.
pub struct AbsPoint {
    row: u64 = 0,
    col: u64 = 0,

    static fn init(row: u64, col: u64): AbsPoint {
        return AbsPoint{ row: row, col: col };
    }

    fn eql(other: AbsPoint): bool { return _.row == other.row && _.col == other.col; }

    fn lessThan(other: AbsPoint): bool {
        return _.row < other.row || (_.row == other.row && _.col < other.col);
    }
}

pub enum SelectionKind: u8 {
    Char = 0,
    Word = 1,
    Line = 2,
    Block = 3,
}

pub struct NormalizedSelection {
    start: AbsPoint = AbsPoint{},
    end: AbsPoint = AbsPoint{},
    kind: SelectionKind = SelectionKind.Char,
}

/// Active terminal text selection supporting linear (`Char`/`Word`/`Line`) and rectangular (`Block`).
pub struct Selection {
    anchor: AbsPoint = AbsPoint{},
    focus: AbsPoint = AbsPoint{},
    kind: SelectionKind = SelectionKind.Char,

    static fn init(anchor: AbsPoint, focus: AbsPoint, kind: SelectionKind): Selection {
        return Selection{ anchor: anchor, focus: focus, kind: kind };
    }

    fn normalized(): NormalizedSelection {
        if (_.kind == SelectionKind.Block) {
            const r0 = if (_.anchor.row <= _.focus.row) _.anchor.row else _.focus.row;
            const r1 = if (_.anchor.row >= _.focus.row) _.anchor.row else _.focus.row;
            const c0 = if (_.anchor.col <= _.focus.col) _.anchor.col else _.focus.col;
            const c1 = if (_.anchor.col >= _.focus.col) _.anchor.col else _.focus.col;
            return NormalizedSelection{
                start: AbsPoint.init(r0, c0),
                end: AbsPoint.init(r1, c1),
                kind: SelectionKind.Block,
            };
        }
        if (_.anchor.lessThan(_.focus) || _.anchor.eql(_.focus)) {
            return NormalizedSelection{ start: _.anchor, end: _.focus, kind: _.kind };
        }
        return NormalizedSelection{ start: _.focus, end: _.anchor, kind: _.kind };
    }

    fn containsCell(abs_row: u64, col: u64): bool {
        const n = _.normalized();
        if (abs_row < n.start.row || abs_row > n.end.row) return false;
        if (n.kind == SelectionKind.Line) return true;
        if (n.kind == SelectionKind.Block) {
            return col >= n.start.col && col <= n.end.col;
        }
        if (n.start.row == n.end.row) {
            return col >= n.start.col && col <= n.end.col;
        }
        if (abs_row == n.start.row) return col >= n.start.col;
        if (abs_row == n.end.row) return col <= n.end.col;
        return true;
    }

    fn eql(other: Selection): bool {
        return _.anchor.eql(other.anchor) && _.focus.eql(other.focus) && _.kind == other.kind;
    }
}

// ============================================================================
// Word & Logical-Line Expansion
// ============================================================================

fn isWordChar(cp: u32): bool {
    if (cp <= 32 || cp == 127) return false;
    if ((cp >= 48 && cp <= 57) || (cp >= 65 && cp <= 90) || (cp >= 97 && cp <= 122)) return true;
    if (cp == 95 || cp == 45 || cp == 46 || cp == 47 || cp == 58 || cp == 126) return true;
    return cp >= 128;
}

fn screenIndexForAbs(sc: *const ScreenBuffer, abs_row: u64): usize? {
    if (abs_row < sc.evicted_rows) return null;
    const rel = (abs_row - sc.evicted_rows) as usize;
    if (rel >= sc.totalRows()) return null;
    return rel;
}

/// Expands a double-click at `pt` into a `SelectionKind.Word` spanning contiguous word cells.
pub fn expandWordSelection(term: *VtTerminal, pt: AbsPoint): Selection {
    const sc = term.activeScreen();
    const idx = screenIndexForAbs(sc, pt.row) ?? return Selection.init(pt, pt, SelectionKind.Word);
    const cells = sc.rowCellsAt(idx);
    if (cells.len == 0) return Selection.init(pt, pt, SelectionKind.Word);
    let col: usize = if ((pt.col as usize) < cells.len) (pt.col as usize) else (cells.len - 1);
    if (cells[col].isWideCont() && col > 0) col -= 1;
    const target_word = isWordChar(cells[col].codepoint);
    let lo = col;
    while (lo > 0) {
        let prev = lo - 1;
        if (cells[prev].isWideCont() && prev > 0) prev -= 1;
        if (isWordChar(cells[prev].codepoint) != target_word) break;
        lo = prev;
    }
    let hi = col;
    if (cells[hi].width == 2 && hi + 1 < cells.len) hi += 1;
    while (hi + 1 < cells.len) {
        const nxt = hi + 1;
        if (cells[nxt].isWideCont()) { hi = nxt; continue; }
        if (isWordChar(cells[nxt].codepoint) != target_word) break;
        hi = nxt;
        if (cells[hi].width == 2 && hi + 1 < cells.len) hi += 1;
    }
    return Selection.init(AbsPoint.init(pt.row, lo as u64), AbsPoint.init(pt.row, hi as u64), SelectionKind.Word);
}

/// Expands a triple-click at `pt` across the full soft-wrapped logical line.
pub fn expandLineSelection(term: *VtTerminal, pt: AbsPoint): Selection {
    const sc = term.activeScreen();
    const idx = screenIndexForAbs(sc, pt.row) ?? return Selection.init(pt, pt, SelectionKind.Line);
    let first = idx;
    while (first > 0) {
        const prev_m = sc.rowMetaAt(first - 1) ?? break;
        if (!prev_m.wrapped) break;
        first -= 1;
    }
    let last = idx;
    const total = sc.totalRows();
    while (last + 1 < total) {
        const cur_m = sc.rowMetaAt(last) ?? break;
        if (!cur_m.wrapped) break;
        last += 1;
    }
    const max_col: u64 = if (sc.cols > 0) ((sc.cols - 1) as u64) else 0;
    return Selection.init(
        AbsPoint.init(sc.evicted_rows + (first as u64), 0),
        AbsPoint.init(sc.evicted_rows + (last as u64), max_col),
        SelectionKind.Line,
    );
}

// ============================================================================
// Plain-Text & Sanitized HTML Copy Extraction
// ============================================================================

fn appendCellUtf8(pool: *const GraphemePool, cell: TermCell, out: *OwnedBytes): void ! RaiiColError {
    if (cell.isWideCont()) return;
    if (cell.grapheme_id != 0) {
        out.appendSlice(pool.sliceOf(cell.grapheme_id))?;
        return;
    }
    let buf: [4]u8 = [0; 4];
    const n = encodeUtf8(cell.codepoint, buf[0..4]) catch 0;
    out.appendSlice(buf[0..n])?;
}

/// Extracts selected plain text (respecting soft-wrap joins, skipping wide continuations,
/// expanding combining graphemes, and trimming trailing blanks on non-wrapped rows).
pub fn extractSelectionText(alloc: std.mem.Allocator, term: *VtTerminal, sel: Selection): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();

    const sc = term.activeScreen();
    const gpool = &term.graphemes;
    const n = sel.normalized();
    const total = sc.totalRows();
    if (total == 0) { ok = true; return out; }

    let r = n.start.row;
    while (r <= n.end.row) : (r += 1) {
        if (r > n.start.row) {
            const prev_idx = screenIndexForAbs(sc, r - 1);
            let was_wrapped = false;
            if (pi := prev_idx) {
                if (pm := sc.rowMetaAt(pi)) {
                    was_wrapped = pm.wrapped && n.kind != SelectionKind.Block;
                }
            }
            if (!was_wrapped) out.appendByte(10)?;
        }
        const idx = screenIndexForAbs(sc, r) ?? continue;
        const cells = sc.rowCellsAt(idx);
        const meta = sc.rowMetaAt(idx) ?? continue;
        let col_start: usize = 0;
        let col_end: usize = cells.len;
        if (n.kind == SelectionKind.Block) {
            col_start = n.start.col as usize;
            col_end = if ((n.end.col as usize) + 1 < cells.len) ((n.end.col as usize) + 1) else cells.len;
        } else if (n.kind != SelectionKind.Line) {
            if (r == n.start.row) col_start = n.start.col as usize;
            if (r == n.end.row) {
                col_end = if ((n.end.col as usize) + 1 < cells.len) ((n.end.col as usize) + 1) else cells.len;
            }
        }
        if (col_start >= cells.len) continue;
        if (col_start > 0 && cells[col_start].isWideCont()) col_start -= 1;
        if (col_end < cells.len && cells[col_end].isWideCont()) col_end += 1;

        let trim_end = col_end;
        const preserve_trail = meta.wrapped && (r < n.end.row) && n.kind != SelectionKind.Block;
        if (!preserve_trail) {
            while (trim_end > col_start && cells[trim_end - 1].isBlank()) : (trim_end -= 1) {}
        }
        let c = col_start;
        while (c < trim_end) : (c += 1) {
            appendCellUtf8(gpool, cells[c], *out)?;
        }
    }
    ok = true;
    return out;
}

fn appendHtmlEscaped(bytes: []const u8, out: *OwnedBytes): void ! RaiiColError {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        const b = bytes[i];
        if (b == 38) out.appendSlice("&amp;")?
        else if (b == 60) out.appendSlice("&lt;")?
        else if (b == 62) out.appendSlice("&gt;")?
        else if (b == 34) out.appendSlice("&quot;")?
        else if (b == 39) out.appendSlice("&#39;")?
        else out.appendByte(b)?;
    }
}

/// Extracts selected cells as sanitized `<pre>` HTML preserving foreground/background colors
/// and bold/italic/underline/strike styles (matching Blood's `selected_html`).
pub fn extractSelectionHtml(
    alloc: std.mem.Allocator,
    term: *VtTerminal,
    sel: Selection,
    palette: TermPalette,
    max_bytes: usize,
): (OwnedBytes?) ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();

    const sc = term.activeScreen();
    const gpool = &term.graphemes;
    const n = sel.normalized();
    const bg_def = palette.bg();
    const fg_def = palette.fg();
    out.appendFmt(
        "<pre style=\"background:#{x:0>2}{x:0>2}{x:0>2};color:#{x:0>2}{x:0>2}{x:0>2};font-family:monospace\">",
        .{ bg_def.r, bg_def.g, bg_def.b, fg_def.r, fg_def.g, fg_def.b },
    )?;

    let cell_tmp = OwnedBytes.init(alloc);
    let r = n.start.row;
    while (r <= n.end.row) : (r += 1) {
        if (out.length() > max_bytes) return null;
        if (r > n.start.row) {
            const prev_idx = screenIndexForAbs(sc, r - 1);
            let was_wrapped = false;
            if (pi := prev_idx) {
                if (pm := sc.rowMetaAt(pi)) was_wrapped = pm.wrapped && n.kind != SelectionKind.Block;
            }
            if (!was_wrapped) out.appendByte(10)?;
        }
        const idx = screenIndexForAbs(sc, r) ?? continue;
        const cells = sc.rowCellsAt(idx);
        const meta = sc.rowMetaAt(idx) ?? continue;
        let col_start: usize = 0;
        let col_end: usize = cells.len;
        if (n.kind == SelectionKind.Block) {
            col_start = n.start.col as usize;
            col_end = if ((n.end.col as usize) + 1 < cells.len) ((n.end.col as usize) + 1) else cells.len;
        } else if (n.kind != SelectionKind.Line) {
            if (r == n.start.row) col_start = n.start.col as usize;
            if (r == n.end.row) {
                col_end = if ((n.end.col as usize) + 1 < cells.len) ((n.end.col as usize) + 1) else cells.len;
            }
        }
        if (col_start >= cells.len) continue;
        let trim_end = col_end;
        if (!(meta.wrapped && r < n.end.row && n.kind != SelectionKind.Block)) {
            while (trim_end > col_start && cells[trim_end - 1].isBlank()) : (trim_end -= 1) {}
        }

        let c = col_start;
        while (c < trim_end) : (c += 1) {
            const cell = cells[c];
            if (cell.isWideCont()) continue;
            let fg = palette.resolveFg(cell.fg);
            let bg = palette.resolveBg(cell.bg);
            if ((cell.attrs & ATTR_REVERSE) != 0) {
                const tmp_c = fg;
                fg = bg;
                bg = tmp_c;
            }
            const styled = !fg.eql(fg_def) || !bg.eql(bg_def) || (cell.attrs & (ATTR_BOLD | ATTR_ITALIC | ATTR_UNDERLINE | ATTR_UNDERCURL | ATTR_STRIKE | ATTR_DIM)) != 0;
            if (styled) {
                out.appendSlice("<span style=\"")?;
                if (!fg.eql(fg_def)) out.appendFmt("color:#{x:0>2}{x:0>2}{x:0>2};", .{ fg.r, fg.g, fg.b })?;
                if (!bg.eql(bg_def)) out.appendFmt("background:#{x:0>2}{x:0>2}{x:0>2};", .{ bg.r, bg.g, bg.b })?;
                if ((cell.attrs & ATTR_BOLD) != 0) out.appendSlice("font-weight:bold;")?;
                if ((cell.attrs & ATTR_ITALIC) != 0) out.appendSlice("font-style:italic;")?;
                if ((cell.attrs & (ATTR_UNDERLINE | ATTR_UNDERCURL)) != 0) out.appendSlice("text-decoration:underline;")?;
                if ((cell.attrs & ATTR_STRIKE) != 0) out.appendSlice("text-decoration:line-through;")?;
                out.appendSlice("\">")?;
            }
            cell_tmp.clearRetainingCapacity();
            appendCellUtf8(gpool, cell, *cell_tmp)?;
            appendHtmlEscaped(cell_tmp.asSlice(), *out)?;
            if (styled) out.appendSlice("</span>")?;
            if (out.length() > max_bytes) return null;
        }
    }
    out.appendSlice("</pre>")?;
    ok = true;
    return out;
}

// ============================================================================
// Scrollback Search & Soft-Wrap Logical Line Extraction
// ============================================================================

/// One match hit returned by `searchScrollback`.
pub struct SearchMatch {
    abs_row: u64 = 0,
    start_col: u64 = 0,
    end_col: u64 = 0,

    fn eql(other: SearchMatch): bool {
        return _.abs_row == other.abs_row && _.start_col == other.start_col && _.end_col == other.end_col;
    }
}

fn asciiLowerByte(b: u8): u8 { return if (b >= 65 && b <= 90) (b + 32) else b; }

fn matchAtOffset(hay: []const u8, at: usize, needle: []const u8, case_sensitive: bool): bool {
    if (at + needle.len > hay.len) return false;
    if (case_sensitive) return std.mem.eql(u8, hay[at..at + needle.len], needle);
    let k: usize = 0;
    while (k < needle.len) : (k += 1) {
        if (asciiLowerByte(hay[at + k]) != asciiLowerByte(needle[k])) return false;
    }
    return true;
}

/// Joins the soft-wrapped logical line containing `abs_row` into `out_map` with exact cell->byte spans.
pub fn extractLogicalLine(term: *VtTerminal, abs_row: u64, out_map: *LogicalLineMap): void ! RaiiColError {
    out_map.clear();
    const sc = term.activeScreen();
    const gpool = &term.graphemes;
    const idx = screenIndexForAbs(sc, abs_row) ?? return;
    let first = idx;
    while (first > 0) {
        const pm = sc.rowMetaAt(first - 1) ?? break;
        if (!pm.wrapped) break;
        first -= 1;
    }
    let last = idx;
    const total = sc.totalRows();
    while (last + 1 < total) {
        const cm = sc.rowMetaAt(last) ?? break;
        if (!cm.wrapped) break;
        last += 1;
    }
    let tmp = OwnedBytes.init(term.alloc);
    let r = first;
    while (r <= last) : (r += 1) {
        const cells = sc.rowCellsAt(r);
        const m = sc.rowMetaAt(r) ?? continue;
        let used = cells.len;
        if (!m.wrapped) {
            while (used > 0 && cells[used - 1].isBlank()) : (used -= 1) {}
        }
        const cur_abs = sc.evicted_rows + (r as u64);
        let c: usize = 0;
        while (c < used) : (c += 1) {
            const cell = cells[c];
            if (cell.isWideCont()) continue;
            tmp.clearRetainingCapacity();
            appendCellUtf8(gpool, cell, *tmp)?;
            out_map.appendCell(cur_abs, c as u64, if (cell.width == 0) 1 else cell.width, tmp.asSlice())?;
        }
    }
}

/// Searches scrollback + live screen across soft-wrapped logical lines for `query`.
pub fn searchScrollback(
    alloc: std.mem.Allocator,
    term: *VtTerminal,
    query: []const u8,
    case_sensitive: bool,
    out: *ManagedVec<SearchMatch>,
): void ! RaiiColError {
    out.clearRetainingCapacity();
    if (query.len == 0) return;
    const sc = term.activeScreen();
    const gpool = &term.graphemes;
    const total = sc.totalRows();
    let line_map = LogicalLineMap.init(alloc);
    let tmp = OwnedBytes.init(alloc);

    let r: usize = 0;
    while (r < total) {
        line_map.clear();
        let line_end = r;
        while (line_end + 1 < total) {
            const cm = sc.rowMetaAt(line_end) ?? break;
            if (!cm.wrapped) break;
            line_end += 1;
        }
        let rr = r;
        while (rr <= line_end) : (rr += 1) {
            const cells = sc.rowCellsAt(rr);
            const m = sc.rowMetaAt(rr) ?? continue;
            let used = cells.len;
            if (!m.wrapped) {
                while (used > 0 && cells[used - 1].isBlank()) : (used -= 1) {}
            }
            const cur_abs = sc.evicted_rows + (rr as u64);
            let c: usize = 0;
            while (c < used) : (c += 1) {
                const cell = cells[c];
                if (cell.isWideCont()) continue;
                tmp.clearRetainingCapacity();
                appendCellUtf8(gpool, cell, *tmp)?;
                line_map.appendCell(cur_abs, c as u64, if (cell.width == 0) 1 else cell.width, tmp.asSlice())?;
            }
        }

        const text = line_map.text.asSlice();
        const cell_sl = line_map.cells.asSlice();
        let pos: usize = 0;
        while (pos + query.len <= text.len) {
            if (matchAtOffset(text, pos, query, case_sensitive)) {
                const end_b = pos + query.len;
                let found_row: u64 = sc.evicted_rows + (r as u64);
                let start_col: u64 = 0;
                let end_col: u64 = 1;
                let started = false;
                let ci: usize = 0;
                while (ci < cell_sl.len) : (ci += 1) {
                    const cm = cell_sl[ci];
                    if (cm.byte_end > pos && cm.byte_start < end_b) {
                        if (!started) {
                            found_row = cm.row;
                            start_col = cm.col;
                            end_col = cm.col + (cm.width as u64);
                            started = true;
                        } else if (cm.row == found_row) {
                            end_col = cm.col + (cm.width as u64);
                        }
                    }
                }
                if (started) {
                    out.push(SearchMatch{ abs_row: found_row, start_col: start_col, end_col: end_col })?;
                }
                pos = end_b;
            } else {
                pos += 1;
            }
        }
        r = line_end + 1;
    }
}
