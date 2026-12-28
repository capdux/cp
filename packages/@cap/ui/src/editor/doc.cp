// Origin: Ported from _ref/blood/pkg/ui/doc/doc.blood, _ref/blood/pkg/ui/doc/contract.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Committed UTF-8 multiline `Document` model: O(log N) `LineIndex` line/col <-> byte offset table,
// UAX #29 grapheme cluster boundary snapping, right/left-biased `EditDelta` offset & span remapping,
// bounded byte-and-count-capped coalescing undo/redo `DocHistory`, dirty revision tracking, and
// revision-reconciled `EditorSession<Key>`. Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { decodeUtf8Lossy, isValidUtf8 } from "cap:unicode";
import {
    ByteSpan, Edge, Selection, nextUtf8Cluster, prevUtf8Cluster,
} from "../text/editCore.cp";

// Core Document Value Types (`contract.blood`)
/// Default coalescing window (750 ms) for consecutive typing/backspace/delete edits.
pub const DOC_COALESCE_WINDOW_NS: u64 = 750_000_000;
/// Maximum history slots pre-reserved at construction regardless of `HistoryLimit.edits`.
pub const DOC_HISTORY_RESERVE_CAP: usize = 64;
/// Re-exported directional UTF-8 byte selection (`anchor` and `caret` may be reversed).
pub type DocSelection = Selection;
/// Re-exported half-open UTF-8 byte span `[start, end)`.
pub type DocByteSpan = ByteSpan;
/// Re-exported cluster-rounding / offset-remapping bias (`Before` / `After`).
pub type DocEdge = Edge;
/// Kind of edit action applied to a `Document`.
pub enum DocEditKind: u8 { Replace = 0, Undo = 1, Redo = 2, }
/// Coalescing category for interactive typing / deletion grouping in undo history.
pub enum EditCoalesceKind: u8 { Separate = 0, Typing = 1, Backspace = 2, ForwardDelete = 3, }
/// Byte offsets in the pre-edit document. Reversed selections are legal.
pub struct DocEdit {
    kind: DocEditKind = DocEditKind.Replace,
    selection: Selection = Selection{},
    text: []const u8 = "",
    static fn replaceRange(sel: Selection, text: []const u8): DocEdit {
        return DocEdit{ kind: DocEditKind.Replace, selection: sel, text: text };
    }
    static fn insert(at: usize, text: []const u8): DocEdit {
        return DocEdit{
            kind: DocEditKind.Replace,
            selection: Selection{ anchor: at, caret: at },
            text: text,
        };
    }
    static fn deleteRange(start: usize, end: usize): DocEdit {
        return DocEdit{
            kind: DocEditKind.Replace,
            selection: Selection{ anchor: start, caret: end },
            text: "",
        };
    }
    static fn undo(): DocEdit { return DocEdit{ kind: DocEditKind.Undo }; }
    static fn redo(): DocEdit { return DocEdit{ kind: DocEditKind.Redo }; }
}
/// One committed splice. `rev` names the resulting document revision, including after undo/redo.
pub struct DocEditDelta {
    at: usize = 0,
    deleted_len: usize = 0,
    inserted_len: usize = 0,
    rev: u64 = 0,
    fn eql(other: DocEditDelta): bool {
        return _.at == other.at
            && _.deleted_len == other.deleted_len
            && _.inserted_len == other.inserted_len
            && _.rev == other.rev;
    }
}
/// Edit-count and retained-byte caps for `DocHistory`.
pub struct HistoryLimit {
    edits: usize = 64,
    bytes: usize = 1_048_576,
    static fn standard(): HistoryLimit { return HistoryLimit{}; }
    static fn init(edits: usize, bytes: usize): HistoryLimit { return HistoryLimit{ edits: edits, bytes: bytes }; }
}
/// 0-based line and column coordinate within a multiline `Document`.
pub struct LineCol {
    line: usize = 0,
    /// UTF-8 byte column offset from the start of `line`.
    col_bytes: usize = 0,
    /// Extended grapheme cluster column offset from the start of `line`.
    col_graphemes: usize = 0,
    fn eql(other: LineCol): bool {
        return _.line == other.line
            && _.col_bytes == other.col_bytes
            && _.col_graphemes == other.col_graphemes;
    }
}
/// Byte offsets delimiting one logical line in the document (`[start, end)` excludes `\n` / `\r\n`).
pub struct LineSpan {
    start: usize = 0,
    /// Exclusive end byte offset before `\n` (and optional preceding `\r`).
    end: usize = 0,
    /// Exclusive end byte offset including trailing newline separator if present.
    end_with_nl: usize = 0,
    fn contentLen(): usize { return if (_.end > _.start) (_.end - _.start) else 0; }
    fn fullLen(): usize { return if (_.end_with_nl > _.start) (_.end_with_nl - _.start) else 0; }
}

// Grapheme Boundary Snapping & Delta Remapping (`doc.blood`)

fn isUtf8Continuation(b: u8): bool { return (b & 0xC0) == 0x80; }
/// Counts occurrences of byte `needle` (`'\n'` = 10) in `bytes`.
pub fn countNewlines(bytes: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) { if (bytes[i] == 10) count += 1; } return count;
}
/// Clamp `at` to `text.len`, then round to an extended grapheme edge: `.Before` to the last
/// edge at or before `at`, `.After` to the first edge at or after `at`.
pub fn snapBoundaryDoc(text: []const u8, at: usize, edge: Edge): usize {
    const n = text.len;
    const p = if (at > n) n else at;
    if (p == 0 || p == n) return p;
    const prev_b = text[p - 1];
    const cur_b = text[p];
    // Fast path: pure ASCII boundary except inside a CRLF cluster.
    if (prev_b < 128 && cur_b < 128 && !(prev_b == 13 && cur_b == 10)) return p;
    let cb = p;
    while (cb > 0 && isUtf8Continuation(text[cb])) { cb -= 1; } let i: usize = if (cb == 0) 0 else prevUtf8Cluster(text, 0, cb);
    while (i < p) {
        const next = nextUtf8Cluster(text, i, n);
        if (next > p) { return if (edge == Edge.Before) i else next; } if (next <= i) break;
        i = next;
    }
    return i;
}
/// Public alias matching Blood `ui.doc.boundary`.
pub fn boundary(text: []const u8, at: usize, edge: Edge): usize { return snapBoundaryDoc(text, at, edge); }
/// Bias-aware byte offset transform across one `DocEditDelta` splice.
pub fn mapOffsetBiased(pos: usize, delta: DocEditDelta, edge: Edge): usize {
    if (pos < delta.at) return pos;
    if (pos - delta.at <= delta.deleted_len) { return if (edge == Edge.Before) delta.at else (delta.at +| delta.inserted_len); }
    if (delta.inserted_len >= delta.deleted_len) { return pos +| (delta.inserted_len - delta.deleted_len); }
    return pos - (delta.deleted_len - delta.inserted_len);
}
/// Like `mapOffsetBiased`, returning `null` when `pos` sits strictly inside `(at, at + deleted_len)`.
pub fn mapOffsetTracked(pos: usize, delta: DocEditDelta, edge: Edge): usize? {
    if (pos > delta.at && pos - delta.at < delta.deleted_len) return null;
    return mapOffsetBiased(pos, delta, edge);
}
/// Right-biased byte transform (`mapOffsetBiased(pos, delta, Edge.After)`).
pub fn mapOffset(pos: usize, delta: DocEditDelta): usize { return mapOffsetBiased(pos, delta, Edge.After); }
/// Right-biased selection transform preserving anchor/caret direction.
pub fn remapSelection(sel: Selection, delta: DocEditDelta): Selection {
    return Selection{ anchor: mapOffset(sel.anchor, delta), caret: mapOffset(sel.caret, delta), };
}
/// Remaps a non-empty half-open `ByteSpan` across `delta` with independent start/end bias.
/// Returns `null` when empty, inverted, or collapsed to empty.
pub fn remapSpan(span: ByteSpan, delta: DocEditDelta, start_edge: Edge, end_edge: Edge): ByteSpan? {
    if (span.start >= span.end) return null;
    const lo = mapOffsetBiased(span.start, delta, start_edge);
    const hi = mapOffsetBiased(span.end, delta, end_edge);
    if (lo < hi) return ByteSpan{ start: lo, end: hi };
    return null;
}

// O(log N) Multiline `LineIndex`
/// Line-start byte offset table for O(log N) `offset <-> LineCol` mapping and line slicing.
/// Invariant: `starts.len >= 1`, `starts[0] == 0`, strictly increasing, every `starts[k]` (`k > 0`)
/// is `1 + pos_of_kth_LF`.
pub struct LineIndex {
    starts: ManagedVec<usize>,
    static fn init(alloc: std.mem.Allocator): LineIndex ! RaiiColError {
        let idx = LineIndex{ starts: ManagedVec<usize>.init(alloc) };
        let ok = false;
        defer if (!ok) idx.~init();
        idx.starts.push(0)?;
        ok = true;
        return idx;
    }
    /// Rebuilds the entire line-start table from `text` in a single linear pass.
    fn rebuild(*_, text: []const u8): void ! RaiiColError {
        _.starts.clearRetainingCapacity();
        _.starts.push(0)?;
        let i: usize = 0;
        while (i < text.len) : (i += 1) {
            if (text[i] == 10) { _.starts.push(i + 1)?; }
        }
    }
    /// Incrementally updates `starts` for a committed splice `[at, at + deleted_len)` -> `inserted`.
    fn applySplice(*_, at: usize, deleted_len: usize, inserted: []const u8): void ! RaiiColError {
        const end = at + deleted_len;
        const first_affected = _.lineOfOffset(at) + 1;
        let last_affected = first_affected;
        while (last_affected < _.starts.len && _.starts.buf[last_affected] <= end) { last_affected += 1; }
        const removed_lines = last_affected - first_affected;
        let ins_nl: usize = 0;
        let k: usize = 0;
        while (k < inserted.len) : (k += 1) { if (inserted[k] == 10) ins_nl += 1; } const old_len = _.starts.len;
        const new_len = old_len - removed_lines + ins_nl;
        if (new_len > old_len) {
            _.starts.reserve(new_len - old_len)?;
            let pad: usize = old_len;
            while (pad < new_len) : (pad += 1) { _.starts.appendAssumeCapacity(0); }
        }
        // Shift trailing line starts and adjust their byte offsets by `inserted.len - deleted_len`.
        const tail_count = old_len - last_affected;
        const dst_tail = first_affected + ins_nl;
        if (tail_count > 0) {
            if (dst_tail > last_affected) {
                let t: usize = tail_count;
                while (t > 0) {
                    t -= 1;
                    const old_off = _.starts.buf[last_affected + t];
                    const shifted = if (inserted.len >= deleted_len)
                        (old_off + (inserted.len - deleted_len))
                    else
                        (old_off - (deleted_len - inserted.len));
                    _.starts.buf[dst_tail + t] = shifted;
                }
            } else {
                let t: usize = 0;
                while (t < tail_count) : (t += 1) {
                    const old_off = _.starts.buf[last_affected + t];
                    const shifted = if (inserted.len >= deleted_len)
                        (old_off + (inserted.len - deleted_len))
                    else
                        (old_off - (deleted_len - inserted.len));
                    _.starts.buf[dst_tail + t] = shifted;
                }
            }
        }
        if (new_len < old_len) { _.starts.truncate(new_len); }
        // Populate newly inserted newline start offsets.
        let write_i = first_affected;
        k = 0;
        while (k < inserted.len) : (k += 1) {
            if (inserted[k] == 10) {
                _.starts.buf[write_i] = at + k + 1;
                write_i += 1;
            }
        }
    }
    fn lineCount(): usize { return if (_.starts.len > 0) _.starts.len else 1; }
    fn lineStart(line: usize): usize {
        if (_.starts.len == 0) return 0;
        const idx = if (line < _.starts.len) line else (_.starts.len - 1);
        return _.starts.buf[idx];
    }
    /// Binary search returning the 0-based line index containing byte `offset`.
    fn lineOfOffset(offset: usize): usize {
        if (_.starts.len <= 1) return 0;
        let lo: usize = 0;
        let hi: usize = _.starts.len;
        while (lo + 1 < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.starts.buf[mid] <= offset) {
                lo = mid;
            } else { hi = mid; }
        }
        return lo;
    }
    /// Returns the `[start, end)` and `[start, end_with_nl)` byte spans of `line`.
    fn lineSpan(text: []const u8, line: usize): LineSpan {
        const count = _.lineCount();
        if (line >= count) return LineSpan{ start: text.len, end: text.len, end_with_nl: text.len };
        const start = _.starts.buf[line];
        const end_with_nl: usize = if (line + 1 < count) _.starts.buf[line + 1] else text.len;
        let end = end_with_nl;
        if (end > start && text[end - 1] == 10) {
            end -= 1;
            if (end > start && text[end - 1] == 13) end -= 1;
        }
        return LineSpan{ start: start, end: end, end_with_nl: end_with_nl };
    }
    /// Converts a UTF-8 byte offset into `(line, col_bytes, col_graphemes)`.
    fn offsetToLineCol(text: []const u8, offset: usize): LineCol {
        const clamped = if (offset > text.len) text.len else offset;
        const line = _.lineOfOffset(clamped);
        const lstart = _.lineStart(line);
        const col_bytes = if (clamped >= lstart) (clamped - lstart) else 0;
        const line_slice = text[lstart..clamped];
        let grapheme_col: usize = 0;
        let pos: usize = 0;
        while (pos < line_slice.len) {
            const next = nextUtf8Cluster(line_slice, pos, line_slice.len);
            if (next <= pos) break;
            pos = next;
            grapheme_col += 1;
        }
        return LineCol{ line: line, col_bytes: col_bytes, col_graphemes: grapheme_col };
    }
    /// Converts a `(line, col_graphemes)` coordinate into a clamped UTF-8 byte offset on `line`.
    fn lineColGraphemesToOffset(text: []const u8, line: usize, col_graphemes: usize): usize {
        const sp = _.lineSpan(text, line);
        const content = text[sp.start..sp.end];
        let pos: usize = 0;
        let g: usize = 0;
        while (g < col_graphemes && pos < content.len) : (g += 1) {
            const next = nextUtf8Cluster(content, pos, content.len);
            if (next <= pos) break;
            pos = next;
        }
        return sp.start + pos;
    }
    /// Converts a `(line, col_bytes)` coordinate into a grapheme-snapped UTF-8 byte offset.
    fn lineColBytesToOffset(text: []const u8, line: usize, col_bytes: usize): usize {
        const sp = _.lineSpan(text, line);
        const max_col = sp.contentLen();
        const clamped = if (col_bytes > max_col) max_col else col_bytes;
        return snapBoundaryDoc(text, sp.start + clamped, Edge.Before);
    }
    /// Counts UTF-16 code units from the start of `offset`'s line up to `offset` (for LSP / IME).
    fn utf16ColAt(text: []const u8, offset: usize): usize {
        const clamped = if (offset > text.len) text.len else offset;
        const lstart = _.lineStart(_.lineOfOffset(clamped));
        let units: usize = 0;
        let pos: usize = lstart;
        while (pos < clamped) {
            const decoded = decodeUtf8Lossy(text[0..clamped], pos);
            const step: usize = if (decoded.len > 0) (decoded.len as usize) else 1;
            units += if (decoded.codepoint >= 0x10000) 2 else 1;
            pos += step;
        }
        return units;
    }
    fn deinit(*_) { _.starts.deinit(); }
    ~init() { _.deinit(); }
}

// Bounded Coalescing Undo/Redo `DocHistory` (`doc.blood`)
/// One committed splice retained on the undo or redo stack.
pub struct DocChange {
    delta: DocEditDelta = DocEditDelta{},
    removed: OwnedBytes,
    inserted: OwnedBytes,
    coalesce: EditCoalesceKind = EditCoalesceKind.Separate,
    timestamp_ns: u64 = 0,
    sel_before: Selection = Selection{},
    sel_after: Selection = Selection{},
    fn retainedBytes(): usize { return _.delta.deleted_len +| _.delta.inserted_len; }
    fn deinit(*_) { _.removed.deinit(); _.inserted.deinit(); }
}
/// Bounded undo and redo history owned by `Document`.
/// Maintains exact `undo_bytes` and `redo_bytes` accounting with count and byte cap eviction.
pub struct DocHistory {
    alloc: std.mem.Allocator,
    limit: HistoryLimit = HistoryLimit{},
    undo: ManagedVec<DocChange>,
    redo: ManagedVec<DocChange>,
    undo_bytes: usize = 0,
    redo_bytes: usize = 0,
    static fn init(alloc: std.mem.Allocator, limit: HistoryLimit): DocHistory ! RaiiColError {
        const cap: usize = if (limit.edits < DOC_HISTORY_RESERVE_CAP) limit.edits else DOC_HISTORY_RESERVE_CAP;
        let h = DocHistory{
            alloc: alloc,
            limit: limit,
            undo: ManagedVec<DocChange>.init(alloc),
            redo: ManagedVec<DocChange>.init(alloc),
        };
        let ok = false;
        defer if (!ok) h.~init();
        if (cap > 0) {
            h.undo.reserve(cap)?;
            h.redo.reserve(cap)?;
        }
        ok = true;
        return h;
    }
    fn undoLen(): usize { return _.undo.len; }
    fn redoLen(): usize { return _.redo.len; }
    fn undoBytes(): usize { return _.undo_bytes; }
    fn redoBytes(): usize { return _.redo_bytes; }
    fn clearRedo(*_) {
        let i: usize = 0;
        while (i < _.redo.len) : (i += 1) { _.redo.buf[i].deinit(); } _.redo.clearRetainingCapacity();
        _.redo_bytes = 0;
    }
    fn clearUndo(*_) {
        let i: usize = 0;
        while (i < _.undo.len) : (i += 1) { _.undo.buf[i].deinit(); } _.undo.clearRetainingCapacity();
        _.undo_bytes = 0;
    }
    fn clearAll(*_) { _.clearUndo(); _.clearRedo(); }
    fn shiftBytes(*_, d: DocEditDelta, to_redo: bool): bool {
        const max_u = std.math.maxInt(usize);
        if (d.deleted_len > max_u - d.inserted_len) return false;
        const sz = d.deleted_len + d.inserted_len;
        if (to_redo) {
            if (sz > _.undo_bytes || sz > max_u - _.redo_bytes) return false;
            _.undo_bytes -= sz;
            _.redo_bytes += sz;
        } else {
            if (sz > _.redo_bytes || sz > max_u - _.undo_bytes) return false;
            _.redo_bytes -= sz;
            _.undo_bytes += sz;
        }
        return true;
    }
    static fn dropFrontCount(stack: &ManagedVec<DocChange>, rem_edits: *usize, rem_bytes: *usize): usize {
        let i: usize = stack.len;
        while (i > 0) {
            if (rem_edits.* == 0) return i;
            const d = stack.buf[i - 1].delta;
            if (d.deleted_len > rem_bytes.* || d.inserted_len > rem_bytes.* - d.deleted_len) return i;
            rem_edits.* -= 1;
            rem_bytes.* -= d.deleted_len + d.inserted_len;
            i -= 1;
        }
        return 0;
    }
    static fn dropFrontEntries(stack: *ManagedVec<DocChange>, drop_n: usize) {
        if (drop_n == 0) return;
        const n = if (drop_n > stack.len) stack.len else drop_n;
        let i: usize = 0;
        while (i < n) : (i += 1) { stack.buf[i].deinit(); } const keep = stack.len - n;
        let k: usize = 0;
        while (k < keep) : (k += 1) { stack.buf[k] = stack.buf[n + k]; } stack.truncate(keep);
    }
    fn trimEvict(*_) {
        const ulen = _.undo.len;
        let rem_edits = _.limit.edits;
        let rem_bytes = _.limit.bytes;
        const drop_redo = DocHistory.dropFrontCount(&_.redo, *rem_edits, *rem_bytes);
        _.redo_bytes = _.limit.bytes - rem_bytes;
        let drop_undo: usize = 0;
        if (drop_redo > 0) {
            _.undo_bytes = 0;
            drop_undo = ulen;
        } else {
            const before_undo = rem_bytes;
            drop_undo = DocHistory.dropFrontCount(&_.undo, *rem_edits, *rem_bytes);
            _.undo_bytes = before_undo - rem_bytes;
        }
        if (drop_undo > 0) DocHistory.dropFrontEntries(*_.undo, drop_undo);
        if (drop_redo > 0) DocHistory.dropFrontEntries(*_.redo, drop_redo);
    }
    fn trim(*_) {
        const ulen = _.undo.len;
        const rlen = _.redo.len;
        if (ulen <= _.limit.edits && rlen <= _.limit.edits - ulen
            && _.undo_bytes <= _.limit.bytes && _.redo_bytes <= _.limit.bytes - _.undo_bytes)
        { return; }
        _.trimEvict();
    }
    /// Attempts to coalesce a contiguous typing/backspace/forward-delete edit into the top undo entry.
    /// Returns `true` if merged in place.
    fn tryCoalesce(
        *_,
        delta: DocEditDelta,
        removed: []const u8,
        inserted: []const u8,
        kind: EditCoalesceKind,
        now_ns: u64,
        sel_after: Selection,
    ): bool ! RaiiColError {
        if (kind == EditCoalesceKind.Separate || _.undo.len == 0) return false;
        const top_i = _.undo.len - 1;
        let top = *_.undo.buf[top_i];
        if (top.coalesce != kind) return false;
        if (now_ns > 0 && top.timestamp_ns > 0) {
            if (now_ns < top.timestamp_ns || (now_ns - top.timestamp_ns) > DOC_COALESCE_WINDOW_NS) return false;
        }
        // Typing: sequential pure insertion at end of prior insertion (break on newline).
        if (kind == EditCoalesceKind.Typing && removed.len == 0 && inserted.len > 0) {
            if (std.mem.indexOfScalar(u8, inserted, 10) != null) return false;
            if (delta.at == top.delta.at + top.delta.inserted_len) {
                if (inserted.len > _.limit.bytes || top.retainedBytes() > _.limit.bytes - inserted.len) return false;
                top.inserted.appendSlice(inserted)?;
                top.delta.inserted_len += inserted.len;
                top.delta.rev = delta.rev;
                top.timestamp_ns = now_ns;
                top.sel_after = sel_after;
                _.undo_bytes += inserted.len;
                _.trim();
                return true;
            }
        }
        // Backspace: sequential pure deletion immediately before prior deletion start.
        if (kind == EditCoalesceKind.Backspace && inserted.len == 0 && removed.len > 0 && top.delta.inserted_len == 0) {
            if (delta.at + delta.deleted_len == top.delta.at) {
                if (removed.len > _.limit.bytes || top.retainedBytes() > _.limit.bytes - removed.len) return false;
                let combined = OwnedBytes.init(_.alloc);
                let ok = false;
                defer if (!ok) combined.~init();
                combined.reserve(removed.len + top.removed.len)?;
                combined.appendSlice(removed)?;
                combined.appendSlice(top.removed.asSlice())?;
                top.removed.deinit();
                top.removed = move combined;
                ok = true;
                top.delta.at = delta.at;
                top.delta.deleted_len += removed.len;
                top.delta.rev = delta.rev;
                top.timestamp_ns = now_ns;
                top.sel_after = sel_after;
                _.undo_bytes += removed.len;
                _.trim();
                return true;
            }
        }
        // ForwardDelete: sequential pure deletion at the exact same offset.
        if (kind == EditCoalesceKind.ForwardDelete && inserted.len == 0 && removed.len > 0 && top.delta.inserted_len == 0) {
            if (delta.at == top.delta.at) {
                if (removed.len > _.limit.bytes || top.retainedBytes() > _.limit.bytes - removed.len) return false;
                top.removed.appendSlice(removed)?;
                top.delta.deleted_len += removed.len;
                top.delta.rev = delta.rev;
                top.timestamp_ns = now_ns;
                top.sel_after = sel_after;
                _.undo_bytes += removed.len;
                _.trim();
                return true;
            }
        }
        return false;
    }
    fn remember(*_, move change: DocChange): void ! RaiiColError {
        const d = change.delta;
        _.clearRedo();
        if (_.limit.edits == 0 || d.deleted_len > _.limit.bytes || d.inserted_len > _.limit.bytes - d.deleted_len) {
            let dropped = move change;
            dropped.deinit();
            _.clearUndo();
            return;
        } else {
            const size = d.deleted_len + d.inserted_len;
            _.undo.reserve(1)?;
            _.undo.appendAssumeCapacity(move change);
            if (_.undo.len <= _.limit.edits && _.undo_bytes <= _.limit.bytes && size <= _.limit.bytes - _.undo_bytes) {
                _.undo_bytes += size;
                return;
            }
            _.trimEvict();
        }
    }
    fn deinit(*_) { _.clearAll(); _.undo.deinit(); _.redo.deinit(); }
    ~init() { _.deinit(); }
}

// Multiline `Document` & `EditorSession<Key>` (`contract.blood`, `doc.blood`)
/// Replaces `target[start..end]` with `insert`, appending in place at tail for O(1) amortized growth.
fn spliceOwnedBytes(alloc: std.mem.Allocator, target: *OwnedBytes, start: usize, end: usize, insert: []const u8): void ! RaiiColError {
    const len = target.len;
    if (start == len && end == len) {
        if (insert.len > 0) target.appendSlice(insert)?;
        return;
    }
    const del_len = end - start;
    const new_len = len - del_len + insert.len;
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    if (new_len > 0) out.reserve(new_len)?;
    const src = target.asSlice();
    if (start > 0) out.appendSlice(src[0..start])?;
    if (insert.len > 0) out.appendSlice(insert)?;
    if (end < len) out.appendSlice(src[end..len])?;
    target.deinit();
    target.* = move out;
    ok = true;
}
/// Sole writer of a committed UTF-8 multiline document. Revision 0 names the initial text.
/// Every committed edit updates `text`, `newlines`, `line_index`, `rev`, `last_delta`, and `history`.
pub struct Document {
    alloc: std.mem.Allocator,
    text: OwnedBytes,
    newlines: usize = 0,
    rev: u64 = 0,
    saved_rev: u64 = 0,
    history: DocHistory,
    line_index: LineIndex,
    last_delta: DocEditDelta? = null,
    static fn init(alloc: std.mem.Allocator, initial_text: []const u8, limit: HistoryLimit): Document ! RaiiColError {
        let txt = OwnedBytes.init(alloc);
        let txt_ok = false;
        defer if (!txt_ok) txt.~init();
        if (initial_text.len > 0) txt.appendSlice(initial_text)?;
        let hist = DocHistory.init(alloc, limit)?;
        let hist_ok = false;
        defer if (!hist_ok) hist.~init();
        let lidx = LineIndex.init(alloc)?;
        let lidx_ok = false;
        defer if (!lidx_ok) lidx.~init();
        lidx.rebuild(txt.asSlice())?;
        const nl = countNewlines(txt.asSlice());
        txt_ok = true;
        hist_ok = true;
        lidx_ok = true;
        return Document{
            alloc: alloc,
            text: move txt,
            newlines: nl,
            rev: 0,
            saved_rev: 0,
            history: move hist,
            line_index: move lidx,
            last_delta: null,
        };
    }
    fn revVal(): u64 { return _.rev; }
    fn savedRev(): u64 { return _.saved_rev; }
    fn isDirty(): bool { return _.rev != _.saved_rev; }
    fn markSaved(*_) { _.saved_rev = _.rev; }
    fn undoLen(): usize { return _.history.undoLen(); }
    fn redoLen(): usize { return _.history.redoLen(); }
    fn len(): usize { return _.text.len; }
    fn isEmpty(): bool { return _.text.len == 0; }
    fn lineCount(): usize { return _.newlines + 1; }
    fn textSlice(): []const u8 { return _.text.asSlice(); }
    fn lastDelta(): DocEditDelta? { return _.last_delta; }
    fn pushText(out: *OwnedBytes): void ! RaiiColError { if (_.text.len > 0) out.appendSlice(_.text.asSlice())?; }
    fn cloneText(alloc: std.mem.Allocator): OwnedBytes ! RaiiColError { return OwnedBytes.fromSlice(alloc, _.text.asSlice()); }
    fn lineSpan(line: usize): LineSpan { return _.line_index.lineSpan(_.text.asSlice(), line); }
    fn lineText(line: usize): []const u8 { const sp = _.lineSpan(line); return _.text.asSlice()[sp.start..sp.end]; }
    fn offsetToLineCol(offset: usize): LineCol { return _.line_index.offsetToLineCol(_.text.asSlice(), offset); }
    fn lineColToOffset(line: usize, col_graphemes: usize): usize {
        return _.line_index.lineColGraphemesToOffset(_.text.asSlice(), line, col_graphemes);
    }
    fn lineColBytesToOffset(line: usize, col_bytes: usize): usize {
        return _.line_index.lineColBytesToOffset(_.text.asSlice(), line, col_bytes);
    }
    fn utf16ColAt(offset: usize): usize { return _.line_index.utf16ColAt(_.text.asSlice(), offset); }
    fn shiftNewlines(*_, rem_nl: usize, ins_nl: usize) {
        if (rem_nl <= _.newlines) {
            _.newlines = _.newlines - rem_nl + ins_nl;
        } else { _.newlines = countNewlines(_.text.asSlice()); }
    }
    fn commitSplice(*_, at: usize, del_len: usize, ins_len: usize, ins_text: []const u8): DocEditDelta ! RaiiColError {
        const cur = _.text.asSlice();
        const rem_nl = countNewlines(cur[at .. at + del_len]);
        const ins_nl = countNewlines(ins_text);
        const next_rev = _.rev + 1;
        const delta = DocEditDelta{ at: at, deleted_len: del_len, inserted_len: ins_len, rev: next_rev };
        spliceOwnedBytes(_.alloc, *_.text, at, at + del_len, ins_text)?;
        _.line_index.applySplice(at, del_len, ins_text)?;
        _.shiftNewlines(rem_nl, ins_nl);
        _.rev = next_rev;
        _.last_delta = delta;
        return delta;
    }
    fn applyReplaceInternal(
        *_,
        sel: Selection,
        ins_text: []const u8,
        coalesce: EditCoalesceKind,
        now_ns: u64,
    ): DocEditDelta?!RaiiColError {
        const cur = _.text.asSlice();
        const n = cur.len;
        if (sel.anchor > n || sel.caret > n) return null;
        const lo0 = sel.start();
        const hi0 = sel.end();
        const lo = snapBoundaryDoc(cur, lo0, Edge.Before);
        const hi = if (hi0 == lo0) lo else snapBoundaryDoc(cur, hi0, Edge.After);
        if (std.mem.eql(u8, cur[lo..hi], ins_text)) return null;
        let removed = OwnedBytes.init(_.alloc);
        let rem_ok = false;
        defer if (!rem_ok) removed.~init();
        if (hi > lo) removed.appendSlice(cur[lo..hi])?;
        let kept = OwnedBytes.init(_.alloc);
        let kept_ok = false;
        defer if (!kept_ok) kept.~init();
        if (ins_text.len > 0) kept.appendSlice(ins_text)?;
        const delta = _.commitSplice(lo, hi - lo, ins_text.len, ins_text)?;
        const after_caret = lo + ins_text.len;
        const sel_after = Selection{ anchor: after_caret, caret: after_caret };
        if (coalesce != EditCoalesceKind.Separate) {
            _.history.clearRedo();
            if (_.history.tryCoalesce(delta, removed.asSlice(), kept.asSlice(), coalesce, now_ns, sel_after)?) { return delta; }
        }
        _.history.remember(DocChange{
            delta: delta,
            removed: move removed,
            inserted: move kept,
            coalesce: coalesce,
            timestamp_ns: now_ns,
            sel_before: sel,
            sel_after: sel_after,
        })?;
        rem_ok = true;
        kept_ok = true;
        return delta;
    }
    fn applyHistoryStep(*_, to_redo: bool): DocEditDelta?!RaiiColError {
        const count = if (to_redo) _.history.undo.len else _.history.redo.len;
        if (count == 0) return null;
        const d = if (to_redo) _.history.undo.buf[count - 1].delta else _.history.redo.buf[count - 1].delta;
        const del_len = if (to_redo) d.inserted_len else d.deleted_len;
        const ins_len = if (to_redo) d.deleted_len else d.inserted_len;
        const n = _.text.len;
        if (d.at > n || del_len > n - d.at) return null;
        let change = (if (to_redo) _.history.undo.pop() else _.history.redo.pop()) ?? return null;
        let change_moved = false;
        defer if (!change_moved) change.deinit();
        const payload = if (to_redo) change.removed.asSlice() else change.inserted.asSlice();
        const delta = _.commitSplice(d.at, del_len, ins_len, payload)?;
        if (to_redo) {
            _.history.redo.reserve(1)?;
            _.history.redo.appendAssumeCapacity(move change);
        } else {
            _.history.undo.reserve(1)?;
            _.history.undo.appendAssumeCapacity(move change);
        }
        change_moved = true;
        if (_.history.shiftBytes(d, to_redo)) {
            _.history.trim();
        } else { _.history.trimEvict(); }
        return delta;
    }
    /// Applies one non-coalesced edit if `base_rev == _.rev`. Rejects stale bases, OOB offsets,
    /// byte-identical no-ops, and unavailable undo/redo history without writing.
    fn apply(*_, base_rev: u64, edit: DocEdit): DocEditDelta?!RaiiColError {
        if (base_rev != _.rev) return null;
        switch (edit.kind) {
            .Replace => return _.applyReplaceInternal(edit.selection, edit.text, EditCoalesceKind.Separate, 0),
            .Undo => return _.applyHistoryStep(true),
            .Redo => return _.applyHistoryStep(false),
        }
    }
    /// Applies a replace edit with optional interactive undo coalescing (e.g. typing/backspace).
    fn applyCoalesced(
        *_,
        base_rev: u64,
        sel: Selection,
        ins_text: []const u8,
        coalesce: EditCoalesceKind,
        now_ns: u64,
    ): DocEditDelta?!RaiiColError {
        if (base_rev != _.rev) return null;
        return _.applyReplaceInternal(sel, ins_text, coalesce, now_ns);
    }
    fn deinit(*_) { _.text.deinit(); _.history.deinit(); _.line_index.deinit(); }
    ~init() { _.deinit(); }
}
/// Admits `delta` only when it matches `doc.last_delta` and is exactly `seen + 1`, then remaps
/// `sel` once and snaps both endpoints forward to post-edit grapheme cluster boundaries.
pub fn reconcile(sel: Selection, seen: u64, doc: &Document, delta: DocEditDelta): Selection? {
    if (delta.rev == 0 || seen != delta.rev - 1) return null;
    if (delta.rev != doc.rev) return null;
    const last = doc.last_delta ?? return null;
    if (!last.eql(delta)) return null;
    const txt = doc.textSlice();
    if (delta.at > txt.len || delta.inserted_len > txt.len - delta.at) return null;
    const moved = remapSelection(sel, delta);
    return Selection{
        anchor: snapBoundaryDoc(txt, moved.anchor, Edge.After),
        caret: snapBoundaryDoc(txt, moved.caret, Edge.After),
    };
}
/// Pane-local editor session keyed by caller's owner type `Key`. Panes never own a document copy.
pub struct EditorSession<Key> {
    owner: Key,
    selection: Selection = Selection{},
    scroll_y: f32 = 0.0,
    scroll_x: f32 = 0.0,
    preferred_col: usize? = null,
    rev: u64 = 0,
    /// Consumes `doc`'s latest committed delta once when `delta.rev == _.rev + 1`, updating only
    /// `selection` and `rev` while leaving `owner` and scroll offsets untouched.
    fn remap(*_, doc: &Document, delta: DocEditDelta): bool {
        const sel = reconcile(_.selection, _.rev, doc, delta) ?? return false;
        _.selection = sel;
        _.rev = delta.rev;
        _.preferred_col = null;
        return true;
    }
}
