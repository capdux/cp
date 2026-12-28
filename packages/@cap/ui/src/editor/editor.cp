// Origin: Ported from _ref/blood/pkg/ui/editor.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Multi-pane `SharedDocument` backed by `AuthorityRegistry`, multiline editing commands (insert,
// newline auto-indent, multi-line indent/outdent, line-comment toggle, word/line/vertical caret
// navigation with preferred column, duplicate/move lines, find/replace, IME preedit), viewport
// scrolling & hit-testing (`EditorViewport`), and syntax/highlight span tracking (`HighlightTrack`).
// Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { isAsciiAlphanumeric, isWhitespace } from "cap:unicode";
import { Id, NO_KEY, Rect, isFiniteF32, nonnegF32 } from "../gpu/abi.cp";
import {
    AuthorityRegistry, EditorTarget, Mount, Owner, Target,
} from "../routing/authority.cp";
import {
    ByteSpan, CaretUnit, Edge, Selection, nextUtf8Cluster, prevUtf8Cluster,
} from "../text/editCore.cp";
import {
    DocEdit, DocEditDelta, Document, EditCoalesceKind, EditorSession, HistoryLimit,
    LineCol, LineSpan, boundary, remapSpan,
} from "./doc.cp";

// Constants & Editor Vocabulary (`editor.blood`)
/// Authority action tag for a durable `SharedDocument` root owner.
pub const DOC_ACTION_DOCUMENT: u32 = 4;
/// Authority action tag for a mounted editor pane owner.
pub const DOC_ACTION_PANE: u32 = 5;
/// Upper bound on mounted pane slots matching Blood `MAX_SHARED_PANES`.
pub const MAX_SHARED_PANES: usize = (std.math.maxInt(u32) - 1) / 2;
/// Syntax/diagnostic highlight role attached to a half-open byte range.
pub enum HighlightKind: u8 {
    Plain = 0,
    Keyword = 1,
    Type = 2,
    Literal = 3,
    StringLit = 4,
    Comment = 5,
    Operator = 6,
    Function = 7,
    Match = 8,
    Error = 9,
    Warning = 10,
}
/// One half-open byte highlight span tracked across document edits.
pub struct HighlightSpan {
    span: ByteSpan = ByteSpan{},
    kind: HighlightKind = HighlightKind.Plain,
    priority: u8 = 0,
    fn start(): usize { return _.span.start; }
    fn end(): usize { return _.span.end; }
    fn len(): usize { return _.span.len(); }
}
/// Optional syntax highlighter callback invoked when rebuilding highlights for a line/document.
pub type SyntaxHighlightFn = fn ([]const u8, *ManagedVec<HighlightSpan>) void;
/// Highlight & diagnostic span store automatically remapped across `DocEditDelta` commits.
pub struct HighlightTrack {
    spans: ManagedVec<HighlightSpan>,
    rev: u64 = 0,
    static fn init(alloc: std.mem.Allocator): HighlightTrack {
        return HighlightTrack{ spans: ManagedVec<HighlightSpan>.init(alloc) };
    }
    fn clear(*_) { _.spans.clearRetainingCapacity(); }
    fn len(): usize { return _.spans.len; }
    fn asSlice(): []const HighlightSpan { return _.spans.asSlice(); }
    fn push(*_, start: usize, end: usize, kind: HighlightKind, priority: u8): void ! RaiiColError {
        if (end <= start) return;
        _.spans.push(HighlightSpan{
            span: ByteSpan{ start: start, end: end },
            kind: kind,
            priority: priority,
        })?;
    }
    /// Remaps all tracked spans across `delta` (exclusive edges: spans fully replaced are dropped).
    fn reconcile(*_, delta: DocEditDelta) {
        let write: usize = 0;
        let i: usize = 0;
        while (i < _.spans.len) : (i += 1) {
            let item = _.spans.buf[i];
            if (mapped := remapSpan(item.span, delta, Edge.After, Edge.Before)) {
                item.span = mapped;
                _.spans.buf[write] = item;
                write += 1;
            }
        }
        _.spans.truncate(write);
        _.rev = delta.rev;
    }
    /// Collects spans overlapping `[byte_start, byte_end)` into `out`.
    fn queryRange(byte_start: usize, byte_end: usize, out: *ManagedVec<HighlightSpan>): usize ! RaiiColError {
        const before = out.len;
        const ss = _.spans.asSlice();
        let i: usize = 0;
        while (i < ss.len) : (i += 1) {
            if (ss[i].span.end > byte_start && ss[i].span.start < byte_end) { out.push(ss[i])?; } } return out.len - before;
    }
    /// Re-runs an external syntax highlight hook over `text` for `rev`.
    fn runHook(*_, text: []const u8, rev: u64, hook: SyntaxHighlightFn) {
        _.spans.clearRetainingCapacity();
        hook(text, *_.spans);
        _.rev = rev;
    }
    fn deinit(*_) { _.spans.deinit(); }
    ~init() { _.deinit(); }
}

// Viewport Scroll, Visible Line Window & Hit-Testing (`EditorViewport`)
/// Inclusive-exclusive visible line window `[first_line, end_line)` inside a viewport.
pub struct VisibleLines {
    first_line: usize = 0,
    end_line: usize = 0,
    fn count(): usize { return if (_.end_line > _.first_line) (_.end_line - _.first_line) else 0; }
}
/// Multiline editor viewport geometry, scroll offsets, and deterministic monospace/proportional
/// hit-testing & caret placement helpers.
pub struct EditorViewport {
    width_pt: f32 = 800.0,
    height_pt: f32 = 600.0,
    line_height_pt: f32 = 20.0,
    char_width_pt: f32 = 8.0,
    scroll_x: f32 = 0.0,
    scroll_y: f32 = 0.0,
    overscan_lines: usize = 2,
    static fn init(w: f32, h: f32, line_h: f32, char_w: f32): EditorViewport {
        return EditorViewport{
            width_pt: nonnegF32(w),
            height_pt: nonnegF32(h),
            line_height_pt: if (isFiniteF32(line_h) && line_h > 1.0) line_h else 20.0,
            char_width_pt: if (isFiniteF32(char_w) && char_w > 1.0) char_w else 8.0,
        };
    }
    fn contentHeight(total_lines: usize): f32 {
        const lines = if (total_lines > 0) total_lines else 1;
        return (lines as f32) * _.line_height_pt;
    }
    fn maxScrollY(total_lines: usize): f32 {
        const ch = _.contentHeight(total_lines);
        return if (ch > _.height_pt) (ch - _.height_pt) else 0.0;
    }
    fn clampScroll(*_, total_lines: usize) {
        const max_y = _.maxScrollY(total_lines);
        if (!isFiniteF32(_.scroll_y) || _.scroll_y < 0.0) {
            _.scroll_y = 0.0;
        } else if (_.scroll_y > max_y) { _.scroll_y = max_y; } if (!isFiniteF32(_.scroll_x) || _.scroll_x < 0.0) _.scroll_x = 0.0;
    }
    fn scrollBy(*_, dx: f32, dy: f32, total_lines: usize) {
        if (isFiniteF32(dx)) _.scroll_x += dx;
        if (isFiniteF32(dy)) _.scroll_y += dy;
        _.clampScroll(total_lines);
    }
    /// Computes `[first_line, end_line)` visible in the viewport (including `overscan_lines`).
    fn visibleLines(total_lines: usize): VisibleLines {
        if (total_lines == 0) return VisibleLines{ first_line: 0, end_line: 0 };
        const raw_first: usize = (nonnegF32(_.scroll_y) / _.line_height_pt) as usize;
        const first = if (raw_first > _.overscan_lines) (raw_first - _.overscan_lines) else 0;
        const vis_count: usize = ((nonnegF32(_.height_pt) / _.line_height_pt) as usize) + 2 + _.overscan_lines * 2;
        const raw_end = first +| vis_count;
        const end = if (raw_end > total_lines) total_lines else raw_end;
        return VisibleLines{ first_line: first, end_line: end };
    }
    /// Adjusts `scroll_y` minimally so `line` sits fully inside the visible viewport.
    fn ensureLineVisible(*_, line: usize, total_lines: usize) {
        const top = (line as f32) * _.line_height_pt;
        const bottom = top + _.line_height_pt;
        if (top < _.scroll_y) {
            _.scroll_y = top;
        } else if (bottom > _.scroll_y + _.height_pt) { _.scroll_y = bottom - _.height_pt; } _.clampScroll(total_lines);
    }
    /// Adjusts `scroll_x` and `scroll_y` minimally so `offset`'s caret is visible.
    fn ensureCaretVisible(*_, doc: &Document, offset: usize) {
        const lc = doc.offsetToLineCol(offset);
        _.ensureLineVisible(lc.line, doc.lineCount());
        const cx = (lc.col_graphemes as f32) * _.char_width_pt;
        const margin = _.char_width_pt * 2.0;
        if (cx < _.scroll_x) {
            _.scroll_x = cx;
        } else if (cx + margin > _.scroll_x + _.width_pt && _.width_pt > margin) { _.scroll_x = cx + margin - _.width_pt; }
        if (_.scroll_x < 0.0) _.scroll_x = 0.0;
    }
    /// Computes the visual caret rectangle in viewport-local coordinates for `offset`.
    fn caretRect(doc: &Document, offset: usize): Rect {
        const lc = doc.offsetToLineCol(offset);
        return Rect{
            x: (lc.col_graphemes as f32) * _.char_width_pt - _.scroll_x,
            y: (lc.line as f32) * _.line_height_pt - _.scroll_y,
            w: 1.5,
            h: _.line_height_pt,
        };
    }
    /// Maps a viewport-local pointer point `(x, y)` into the nearest UTF-8 byte offset in `doc`.
    fn hitTestOffset(doc: &Document, x: f32, y: f32): usize {
        const total = doc.lineCount();
        if (total == 0) return 0;
        const doc_y = nonnegF32(y + _.scroll_y);
        let line: usize = (doc_y / _.line_height_pt) as usize;
        if (line >= total) line = total - 1;
        const doc_x = nonnegF32(x + _.scroll_x);
        const col_g: usize = @round(doc_x / _.char_width_pt) as usize;
        return doc.lineColToOffset(line, col_g);
    }
    fn pageLines(): usize {
        const n: usize = (nonnegF32(_.height_pt) / _.line_height_pt) as usize;
        return if (n > 1) (n - 1) else 1;
    }
}

// Indentation, Movement Direction & IME Preedit State
/// Multiline editor indentation and comment configuration.
pub struct EditorIndentConfig {
    tab_width: usize = 4,
    use_spaces: bool = true,
    comment_prefix: []const u8 = "// ",
}
/// Caret navigation direction for multiline movement commands.
pub enum CaretMoveDir: u8 {
    Left = 0,
    Right = 1,
    Up = 2,
    Down = 3,
    LineStart = 4,
    LineEnd = 5,
    DocStart = 6,
    DocEnd = 7,
    PageUp = 8,
    PageDown = 9,
}
/// Active window-local IME composition preedit range anchored against a document revision.
pub struct EditorPreedit {
    pane: Owner = Owner{},
    doc_rev: u64 = 0,
    start: usize = 0,
    end: usize = 0,
    cursor_start: u32 = 0,
    cursor_end: u32 = 0,
    text: OwnedBytes,
    static fn init(alloc: std.mem.Allocator): EditorPreedit {
        return EditorPreedit{ text: OwnedBytes.init(alloc) };
    }
    fn slice(): []const u8 { return _.text.asSlice(); }
    fn deinit(*_) { _.text.deinit(); }
    ~init() { _.deinit(); }
}
/// Inclusive line index range `[start_line, end_line]` spanned by a selection.
pub struct SelectedLineRange {
    start_line: usize = 0,
    end_line: usize = 0,
}
/// Result of `SharedDocument.findNext`.
pub struct FindMatch {
    start: usize = 0,
    end: usize = 0,
    line: usize = 0,
}

// Word Boundary Helpers

fn isWordByte(b: u8): bool { return isAsciiAlphanumeric(b) || b == '_' || b >= 0x80; }

fn isSpaceByte(b: u8): bool { return b == ' ' || b == '\t'; }
/// Steps backward one word boundary inside `text` from `pos` (stopping at newlines).
pub fn prevWordOffset(text: []const u8, pos: usize): usize {
    let p = if (pos > text.len) text.len else pos;
    if (p == 0) return 0;
    if (text[p - 1] == 10) return p - 1;
    while (p > 0 && isSpaceByte(text[p - 1])) { p -= 1; } if (p == 0 || text[p - 1] == 10) return p;
    const want_word = isWordByte(text[p - 1]);
    while (p > 0 && text[p - 1] != 10 && !isSpaceByte(text[p - 1]) && isWordByte(text[p - 1]) == want_word) {
        p = prevUtf8Cluster(text, 0, p);
    }
    return p;
}
/// Steps forward one word boundary inside `text` from `pos` (stopping at newlines).
pub fn nextWordOffset(text: []const u8, pos: usize): usize {
    let p = if (pos > text.len) text.len else pos;
    if (p >= text.len) return text.len;
    if (text[p] == 10) return p + 1;
    while (p < text.len && isSpaceByte(text[p])) { p += 1; } if (p >= text.len || text[p] == 10) return p;
    const want_word = isWordByte(text[p]);
    while (p < text.len && text[p] != 10 && !isSpaceByte(text[p]) && isWordByte(text[p]) == want_word) {
        p = nextUtf8Cluster(text, p, text.len);
    }
    return p;
}

// `SharedDocument` & Multi-Pane Multiline Editor (`editor.blood`)
/// Pane session bound to an `AuthorityRegistry` `Owner`.
pub type PaneSession = EditorSession<Owner>;
/// Multi-window shared document owning one `Document`, durable `AuthorityRegistry` lifetimes,
/// pane-local `EditorSession<Owner>` slots (recycled on unmount/remount), `HighlightTrack`,
/// and active IME preedit reconciliation.
pub struct SharedDocument {
    alloc: std.mem.Allocator,
    doc: Document,
    owner: Owner = Owner{},
    panes: ManagedVec<PaneSession>,
    lifetimes: AuthorityRegistry,
    highlights: HighlightTrack,
    preedit_active: bool = false,
    preedit: EditorPreedit,
    /// Creates a new `SharedDocument` registered under `id` with up to `cap` concurrent panes.
    static fn init(
        alloc: std.mem.Allocator,
        id: Id,
        initial_text: []const u8,
        limit: HistoryLimit,
        cap: usize,
    ): SharedDocument?!RaiiColError {
        if (cap > MAX_SHARED_PANES) return null;
        let lifetimes = AuthorityRegistry.init(alloc, cap + 1, cap * 2 + 1)?;
        let lt_ok = false;
        defer if (!lt_ok) lifetimes.~init();
        const owner = lifetimes.attach(id.bits, Mount{ window: 0, parent: null }, DOC_ACTION_DOCUMENT) ?? return null;
        let doc = Document.init(alloc, initial_text, limit)?;
        let doc_ok = false;
        defer if (!doc_ok) doc.~init();
        let panes = ManagedVec<PaneSession>.init(alloc);
        let panes_ok = false;
        defer if (!panes_ok) panes.~init();
        if (cap > 0) panes.reserve(cap)?;
        let highlights = HighlightTrack.init(alloc);
        let preedit = EditorPreedit.init(alloc);
        lt_ok = true;
        doc_ok = true;
        panes_ok = true;
        return SharedDocument{
            alloc: alloc,
            doc: move doc,
            owner: owner,
            panes: move panes,
            lifetimes: move lifetimes,
            highlights: move highlights,
            preedit_active: false,
            preedit: move preedit,
        };
    }
    // --- Accessors ---
    fn docOwner(): Owner { return _.owner; }
    fn rev(): u64 { return _.doc.revVal(); }
    fn isDirty(): bool { return _.doc.isDirty(); }
    fn markSaved(*_) { _.doc.markSaved(); }
    fn len(): usize { return _.doc.len(); }
    fn lineCount(): usize { return _.doc.lineCount(); }
    fn undoLen(): usize { return _.doc.undoLen(); }
    fn redoLen(): usize { return _.doc.redoLen(); }
    fn text(): []const u8 { return _.doc.textSlice(); }
    fn lineText(line: usize): []const u8 { return _.doc.lineText(line); }
    fn lineSpan(line: usize): LineSpan { return _.doc.lineSpan(line); }
    fn offsetToLineCol(offset: usize): LineCol { return _.doc.offsetToLineCol(offset); }
    fn lineColToOffset(line: usize, col_g: usize): usize { return _.doc.lineColToOffset(line, col_g); }
    fn utf16ColAt(offset: usize): usize { return _.doc.utf16ColAt(offset); }
    fn paneSlotCount(): usize { return _.panes.len; }
    fn documentRef(*_): &Document { return &_.doc; }
    fn highlightsRef(*_): &HighlightTrack { return &_.highlights; }
    fn highlightsMut(*_): *HighlightTrack { return *_.highlights; }
    /// Only the exact live pane incarnation under a live document owner owns a session slot.
    fn paneLive(pane_owner: Owner): bool {
        const home = _.lifetimes.right(_.owner.key) ?? return false;
        if (!home.target.owner.eql(_.owner)) return false;
        const r = _.lifetimes.right(pane_owner.key) ?? return false;
        return r.target.owner.eql(pane_owner) && r.target.action == DOC_ACTION_PANE;
    }
    fn findPaneIndex(pane_owner: Owner): usize? {
        if (!_.paneLive(pane_owner)) return null;
        const ps = _.panes.asSlice();
        let i: usize = 0;
        while (i < ps.len) : (i += 1) { if (ps[i].owner.eql(pane_owner)) return i; } return null;
    }
    /// Mounts a new editor pane keyed by `pane_key` on `window`. Reuses retired pane slots.
    fn mount(*_, pane_key: Id, window: u64): Owner?!RaiiColError {
        const home = _.lifetimes.right(_.owner.key) ?? return null;
        if (!home.target.owner.eql(_.owner)) return null;
        const pane_owner = _.lifetimes.attach(pane_key.bits, Mount{ window: window, parent: null }, DOC_ACTION_PANE) ?? return null;
        const fresh = PaneSession{ owner: pane_owner, rev: _.doc.revVal() };
        let i: usize = 0;
        while (i < _.panes.len) : (i += 1) {
            if (!_.paneLive(_.panes.buf[i].owner)) {
                _.panes.buf[i] = fresh;
                return pane_owner;
            }
        }
        _.panes.push(fresh)?;
        return pane_owner;
    }
    /// Retires a mounted pane without affecting the shared document or sibling panes.
    fn unmount(*_, pane_owner: Owner): bool {
        if (!_.paneLive(pane_owner)) return false;
        if (_.preedit_active && _.preedit.pane.eql(pane_owner)) {
            _.preedit_active = false;
            _.preedit.text.clearRetainingCapacity();
        }
        _.lifetimes.retire(pane_owner);
        return true;
    }
    /// Moves a live pane to `dest_window`, rotating its authority epoch while preserving history.
    fn detachPaneToWindow(*_, pane_owner: Owner, dest_window: u64): bool {
        const r = _.lifetimes.right(pane_owner.key) ?? return false;
        if (!r.target.owner.eql(pane_owner) || r.target.window == dest_window) return false;
        return _.lifetimes.moveOwner(pane_owner, Mount{ window: dest_window, parent: null });
    }
    /// Returns the live `EditorTarget` link for a mounted pane on `window` (used by view projection).
    fn editorTargetFor(pane_owner: Owner, field_id: Id, window: u64): EditorTarget? {
        const r = _.lifetimes.right(pane_owner.key) ?? return null;
        if (!r.target.owner.eql(pane_owner) || r.target.window != window || r.target.action != DOC_ACTION_PANE) return null;
        return EditorTarget{ field: field_id, document: _.owner, target: r.target };
    }
    /// Returns a snapshot of `pane_owner`'s session if live.
    fn session(pane_owner: Owner): PaneSession? {
        const idx = _.findPaneIndex(pane_owner) ?? return null;
        return _.panes.buf[idx];
    }
    /// Updates `pane_owner`'s selection and scroll offset when `base_rev == _.rev()`.
    fn position(*_, pane_owner: Owner, base_rev: u64, sel: Selection, scroll_y: f32): bool {
        if (base_rev != _.doc.revVal()) return false;
        const idx = _.findPaneIndex(pane_owner) ?? return false;
        const txt = _.doc.textSlice();
        _.panes.buf[idx].selection = Selection{
            anchor: boundary(txt, sel.anchor, Edge.Before),
            caret: boundary(txt, sel.caret, Edge.Before),
        };
        _.panes.buf[idx].scroll_y = nonnegF32(scroll_y);
        _.panes.buf[idx].preferred_col = null;
        return true;
    }
    /// Remaps all live panes, tracked highlights, and active IME preedit after a committed delta.
    fn reconcileAllPanes(*_, delta: DocEditDelta) {
        let i: usize = 0;
        while (i < _.panes.len) : (i += 1) {
            if (_.paneLive(_.panes.buf[i].owner)) { * = _.panes.buf[i].remap(&_.doc, delta); } } _.highlights.reconcile(delta);
        if (_.preedit_active) {
            const mapped = remapSpan(
                ByteSpan{ start: _.preedit.start, end: _.preedit.end },
                delta,
                Edge.Before,
                Edge.After,
            );
            if (sp := mapped) {
                _.preedit.start = sp.start;
                _.preedit.end = sp.end;
                _.preedit.doc_rev = delta.rev;
            } else {
                _.preedit_active = false;
                _.preedit.text.clearRetainingCapacity();
            }
        }
    }
    /// Sole writer for the committed text and session vector (`editor.blood`).
    fn commit(*_, writer: Owner, base_rev: u64, edit: DocEdit): DocEditDelta?!RaiiColError {
        const pane = _.session(writer) ?? return null;
        if (pane.rev != base_rev) return null;
        const delta = _.doc.apply(base_rev, edit)? ?? return null;
        _.reconcileAllPanes(delta);
        return delta;
    }
    /// Coalescing commit path for interactive typing/backspace/forward-delete.
    fn commitCoalesced(
        *_,
        writer: Owner,
        base_rev: u64,
        sel: Selection,
        ins_text: []const u8,
        coalesce: EditCoalesceKind,
        now_ns: u64,
    ): DocEditDelta?!RaiiColError {
        const pane = _.session(writer) ?? return null;
        if (pane.rev != base_rev) return null;
        const delta = _.doc.applyCoalesced(base_rev, sel, ins_text, coalesce, now_ns)? ?? return null;
        _.reconcileAllPanes(delta);
        return delta;
    }
    // --- IME Preedit Lifecycle ---
    fn beginPreedit(*_, pane_owner: Owner, utf8: []const u8, cursor_start: u32, cursor_end: u32): bool ! RaiiColError {
        const pane = _.session(pane_owner) ?? return false;
        if (pane.rev != _.doc.revVal()) return false;
        const span_start = if (_.preedit_active && _.preedit.pane.eql(pane_owner) && _.preedit.doc_rev == _.doc.revVal())
            _.preedit.start else pane.selection.start();
        const span_end = if (_.preedit_active && _.preedit.pane.eql(pane_owner) && _.preedit.doc_rev == _.doc.revVal())
            _.preedit.end else pane.selection.end();
        _.preedit.text.clearRetainingCapacity();
        if (utf8.len > 0) _.preedit.text.appendSlice(utf8)?;
        _.preedit.pane = pane_owner;
        _.preedit.doc_rev = _.doc.revVal();
        _.preedit.start = span_start;
        _.preedit.end = span_end;
        _.preedit.cursor_start = cursor_start;
        _.preedit.cursor_end = cursor_end;
        _.preedit_active = true;
        return true;
    }
    fn cancelPreedit(*_) { _.preedit_active = false; _.preedit.text.clearRetainingCapacity(); }
    fn commitPreedit(*_, pane_owner: Owner, final_utf8: []const u8): DocEditDelta?!RaiiColError {
        if (!_.preedit_active || !_.preedit.pane.eql(pane_owner)) return null;
        const sel = Selection{ anchor: _.preedit.start, caret: _.preedit.end };
        const cur_rev = _.doc.revVal();
        _.cancelPreedit();
        return _.commit(pane_owner, cur_rev, DocEdit.replaceRange(sel, final_utf8));
    }
    // --- Multiline Interactive Editing Commands ---
    /// Inserts `text` replacing `writer`'s current selection (coalesced when typing single-line).
    fn insertText(*_, writer: Owner, ins_text: []const u8, now_ns: u64): DocEditDelta?!RaiiColError {
        const idx = _.findPaneIndex(writer) ?? return null;
        const sel = _.panes.buf[idx].selection;
        const kind = if (sel.isEmpty() && ins_text.len > 0 && std.mem.indexOfScalar(u8, ins_text, 10) == null)
            EditCoalesceKind.Typing else EditCoalesceKind.Separate;
        const delta = _.commitCoalesced(writer, _.doc.revVal(), sel, ins_text, kind, now_ns)? ?? return null;
        const end_pos = delta.at + delta.inserted_len;
        _.panes.buf[idx].selection = Selection{ anchor: end_pos, caret: end_pos };
        return delta;
    }
    /// Inserts `\n` followed by the leading whitespace indentation of the caret's current line.
    fn insertNewlineAutoIndent(*_, writer: Owner, now_ns: u64): DocEditDelta?!RaiiColError {
        const idx = _.findPaneIndex(writer) ?? return null;
        const sel = _.panes.buf[idx].selection;
        const txt = _.doc.textSlice();
        const lc = _.doc.offsetToLineCol(sel.start());
        const ltxt = _.doc.lineText(lc.line);
        let ws: usize = 0;
        const lim = if (lc.col_bytes < ltxt.len) lc.col_bytes else ltxt.len;
        while (ws < lim && isSpaceByte(ltxt[ws])) { ws += 1; } let buf = OwnedBytes.init(_.alloc);
        defer buf.~init();
        buf.reserve(1 + ws)?;
        buf.appendByte('\n')?;
        if (ws > 0) buf.appendSlice(ltxt[0..ws])?;
        const delta = _.commitCoalesced(writer, _.doc.revVal(), sel, buf.asSlice(), EditCoalesceKind.Separate, now_ns)? ?? return null;
        const end_pos = delta.at + delta.inserted_len;
        _.panes.buf[idx].selection = Selection{ anchor: end_pos, caret: end_pos };
        return delta;
    }
    /// Deletes backward from `writer`'s selection by `unit` (`Grapheme`, `Word`, or `Line`).
    fn deleteBackward(*_, writer: Owner, unit: CaretUnit, now_ns: u64): DocEditDelta?!RaiiColError {
        const idx = _.findPaneIndex(writer) ?? return null;
        const sel = _.panes.buf[idx].selection;
        let del_sel = sel;
        if (sel.isEmpty()) {
            const caret = sel.caret;
            if (caret == 0) return null;
            const txt = _.doc.textSlice();
            let target: usize = caret;
            switch (unit) {
                .Grapheme => target = prevUtf8Cluster(txt, 0, caret),
                .Word => target = prevWordOffset(txt, caret),
                .Line => {
                    const lc = _.doc.offsetToLineCol(caret);
                    const sp = _.doc.lineSpan(lc.line);
                    target = if (caret > sp.start) sp.start else prevUtf8Cluster(txt, 0, caret);
                },
            }
            del_sel = Selection{ anchor: target, caret: caret };
        }
        const kind = if (sel.isEmpty() && unit == CaretUnit.Grapheme) EditCoalesceKind.Backspace else EditCoalesceKind.Separate;
        const delta = _.commitCoalesced(writer, _.doc.revVal(), del_sel, "", kind, now_ns)? ?? return null;
        _.panes.buf[idx].selection = Selection{ anchor: delta.at, caret: delta.at };
        return delta;
    }
    /// Deletes forward from `writer`'s selection by `unit` (`Grapheme`, `Word`, or `Line`).
    fn deleteForward(*_, writer: Owner, unit: CaretUnit, now_ns: u64): DocEditDelta?!RaiiColError {
        const idx = _.findPaneIndex(writer) ?? return null;
        const sel = _.panes.buf[idx].selection;
        let del_sel = sel;
        if (sel.isEmpty()) {
            const caret = sel.caret;
            const txt = _.doc.textSlice();
            if (caret >= txt.len) return null;
            let target: usize = caret;
            switch (unit) {
                .Grapheme => target = nextUtf8Cluster(txt, caret, txt.len),
                .Word => target = nextWordOffset(txt, caret),
                .Line => {
                    const lc = _.doc.offsetToLineCol(caret);
                    const sp = _.doc.lineSpan(lc.line);
                    target = if (caret < sp.end) sp.end else sp.end_with_nl;
                },
            }
            del_sel = Selection{ anchor: caret, caret: target };
        }
        const kind = if (sel.isEmpty() && unit == CaretUnit.Grapheme) EditCoalesceKind.ForwardDelete else EditCoalesceKind.Separate;
        const delta = _.commitCoalesced(writer, _.doc.revVal(), del_sel, "", kind, now_ns)? ?? return null;
        _.panes.buf[idx].selection = Selection{ anchor: delta.at, caret: delta.at };
        return delta;
    }
    /// Moves `writer`'s caret in `dir` by `unit`, optionally extending selection and preserving `preferred_col`.
    fn moveCaret(*_, writer: Owner, dir: CaretMoveDir, unit: CaretUnit, extend: bool, page_lines: usize): bool {
        const idx = _.findPaneIndex(writer) ?? return false;
        let pane = *_.panes.buf[idx];
        const txt = _.doc.textSlice();
        const total = _.doc.lineCount();
        let next_caret: usize = pane.selection.caret;
        let keep_pref = false;
        switch (dir) {
            .Left => {
                if (!extend && !pane.selection.isEmpty() && unit == CaretUnit.Grapheme) {
                    next_caret = pane.selection.start();
                } else {
                    switch (unit) {
                        .Grapheme => next_caret = prevUtf8Cluster(txt, 0, pane.selection.caret),
                        .Word => next_caret = prevWordOffset(txt, pane.selection.caret),
                        .Line => next_caret = _.doc.lineSpan(_.doc.offsetToLineCol(pane.selection.caret).line).start,
                    }
                }
            },
            .Right => {
                if (!extend && !pane.selection.isEmpty() && unit == CaretUnit.Grapheme) {
                    next_caret = pane.selection.end();
                } else {
                    switch (unit) {
                        .Grapheme => next_caret = nextUtf8Cluster(txt, pane.selection.caret, txt.len),
                        .Word => next_caret = nextWordOffset(txt, pane.selection.caret),
                        .Line => next_caret = _.doc.lineSpan(_.doc.offsetToLineCol(pane.selection.caret).line).end,
                    }
                }
            },
            .Up => {
                const lc = _.doc.offsetToLineCol(pane.selection.caret);
                const pref = pane.preferred_col ?? lc.col_graphemes;
                pane.preferred_col = pref;
                keep_pref = true;
                next_caret = if (lc.line > 0) _.doc.lineColToOffset(lc.line - 1, pref) else 0;
            },
            .Down => {
                const lc = _.doc.offsetToLineCol(pane.selection.caret);
                const pref = pane.preferred_col ?? lc.col_graphemes;
                pane.preferred_col = pref;
                keep_pref = true;
                next_caret = if (lc.line + 1 < total) _.doc.lineColToOffset(lc.line + 1, pref) else txt.len;
            },
            .LineStart => {
                const lc = _.doc.offsetToLineCol(pane.selection.caret);
                next_caret = _.doc.lineSpan(lc.line).start;
            },
            .LineEnd => {
                const lc = _.doc.offsetToLineCol(pane.selection.caret);
                next_caret = _.doc.lineSpan(lc.line).end;
            },
            .DocStart => next_caret = 0,
            .DocEnd => next_caret = txt.len,
            .PageUp => {
                const lc = _.doc.offsetToLineCol(pane.selection.caret);
                const pref = pane.preferred_col ?? lc.col_graphemes;
                pane.preferred_col = pref;
                keep_pref = true;
                const step = if (page_lines > 0) page_lines else 1;
                const target_line = if (lc.line > step) (lc.line - step) else 0;
                next_caret = _.doc.lineColToOffset(target_line, pref);
            },
            .PageDown => {
                const lc = _.doc.offsetToLineCol(pane.selection.caret);
                const pref = pane.preferred_col ?? lc.col_graphemes;
                pane.preferred_col = pref;
                keep_pref = true;
                const step = if (page_lines > 0) page_lines else 1;
                const target_line = if (lc.line + step < total) (lc.line + step) else (total - 1);
                next_caret = _.doc.lineColToOffset(target_line, pref);
            },
        }
        if (!keep_pref) pane.preferred_col = null;
        pane.selection = Selection{
            anchor: if (extend) pane.selection.anchor else next_caret,
            caret: next_caret,
        };
        return true;
    }
    fn selectAll(*_, writer: Owner): bool {
        const idx = _.findPaneIndex(writer) ?? return false;
        _.panes.buf[idx].selection = Selection{ anchor: 0, caret: _.doc.len() };
        _.panes.buf[idx].preferred_col = null;
        return true;
    }
    fn selectLine(*_, writer: Owner): bool {
        const idx = _.findPaneIndex(writer) ?? return false;
        const lc = _.doc.offsetToLineCol(_.panes.buf[idx].selection.caret);
        const sp = _.doc.lineSpan(lc.line);
        _.panes.buf[idx].selection = Selection{ anchor: sp.start, caret: sp.end_with_nl };
        _.panes.buf[idx].preferred_col = null;
        return true;
    }
    fn selectWord(*_, writer: Owner): bool {
        const idx = _.findPaneIndex(writer) ?? return false;
        const txt = _.doc.textSlice();
        const pos = _.panes.buf[idx].selection.caret;
        const lo = prevWordOffset(txt, pos);
        const hi = nextWordOffset(txt, pos);
        _.panes.buf[idx].selection = Selection{ anchor: lo, caret: hi };
        _.panes.buf[idx].preferred_col = null;
        return true;
    }
    fn selectedLineRange(sel: Selection): SelectedLineRange {
        const lo = sel.start();
        const hi = sel.end();
        const lo_lc = _.doc.offsetToLineCol(lo);
        const hi_lc = _.doc.offsetToLineCol(hi);
        const sl = lo_lc.line;
        let el = hi_lc.line;
        if (hi > lo && sl < el && _.doc.lineSpan(el).start == hi) { el -= 1; }
        return SelectedLineRange{ start_line: sl, end_line: el };
    }
    /// Indents all lines spanned by `writer`'s selection as a single atomic undoable edit.
    fn indentLines(*_, writer: Owner, cfg: EditorIndentConfig): DocEditDelta?!RaiiColError {
        const idx = _.findPaneIndex(writer) ?? return null;
        const range = _.selectedLineRange(_.panes.buf[idx].selection);
        const block_start = _.doc.lineSpan(range.start_line).start;
        const block_end = _.doc.lineSpan(range.end_line).end_with_nl;
        const tab_w = if (cfg.tab_width > 0 && cfg.tab_width <= 16) cfg.tab_width else 4;
        let out = OwnedBytes.init(_.alloc);
        defer out.~init();
        let line: usize = range.start_line;
        while (line <= range.end_line) : (line += 1) {
            const sp = _.doc.lineSpan(line);
            if (cfg.use_spaces) {
                let s: usize = 0;
                while (s < tab_w) : (s += 1) { out.appendByte(' ')?; }
            } else { out.appendByte('\t')?; }
            out.appendSlice(_.doc.textSlice()[sp.start..sp.end_with_nl])?;
        }
        const delta = _.commit(writer, _.doc.revVal(), DocEdit.replaceRange(Selection{ anchor: block_start, caret: block_end }, out.asSlice()))? ?? return null;
        _.panes.buf[idx].selection = Selection{ anchor: delta.at, caret: delta.at + delta.inserted_len };
        return delta;
    }
    /// Outdents all lines spanned by `writer`'s selection (removing up to `tab_width` spaces or 1 tab).
    fn outdentLines(*_, writer: Owner, cfg: EditorIndentConfig): DocEditDelta?!RaiiColError {
        const idx = _.findPaneIndex(writer) ?? return null;
        const range = _.selectedLineRange(_.panes.buf[idx].selection);
        const block_start = _.doc.lineSpan(range.start_line).start;
        const block_end = _.doc.lineSpan(range.end_line).end_with_nl;
        const tab_w = if (cfg.tab_width > 0 && cfg.tab_width <= 16) cfg.tab_width else 4;
        let out = OwnedBytes.init(_.alloc);
        defer out.~init();
        const txt = _.doc.textSlice();
        let line: usize = range.start_line;
        while (line <= range.end_line) : (line += 1) {
            const sp = _.doc.lineSpan(line);
            let skip: usize = 0;
            if (sp.start < sp.end && txt[sp.start] == '\t') {
                skip = 1;
            } else {
                while (skip < tab_w && sp.start + skip < sp.end && txt[sp.start + skip] == ' ') { skip += 1; }
            }
            out.appendSlice(txt[sp.start + skip .. sp.end_with_nl])?;
        }
        const delta = _.commit(writer, _.doc.revVal(), DocEdit.replaceRange(Selection{ anchor: block_start, caret: block_end }, out.asSlice()))? ?? return null;
        _.panes.buf[idx].selection = Selection{ anchor: delta.at, caret: delta.at + delta.inserted_len };
        return delta;
    }
    /// Toggles line comments (`prefix`, e.g. `"// "`) across every line touched by `writer`'s selection.
    fn toggleLineComment(*_, writer: Owner, prefix: []const u8): DocEditDelta?!RaiiColError {
        if (prefix.len == 0) return null;
        const idx = _.findPaneIndex(writer) ?? return null;
        const range = _.selectedLineRange(_.panes.buf[idx].selection);
        const block_start = _.doc.lineSpan(range.start_line).start;
        const block_end = _.doc.lineSpan(range.end_line).end_with_nl;
        const txt = _.doc.textSlice();
        // Check whether every non-empty line already starts (after leading whitespace) with `prefix`.
        let all_commented = true;
        let any_nonempty = false;
        let line: usize = range.start_line;
        while (line <= range.end_line) : (line += 1) {
            const ltxt = _.doc.lineText(line);
            let ws: usize = 0;
            while (ws < ltxt.len && isSpaceByte(ltxt[ws])) { ws += 1; } if (ws == ltxt.len) continue;
            any_nonempty = true;
            if (ltxt.len - ws < prefix.len || !std.mem.eql(u8, ltxt[ws .. ws + prefix.len], prefix)) {
                all_commented = false;
                break;
            }
        }
        const uncomment = any_nonempty && all_commented;
        let out = OwnedBytes.init(_.alloc);
        defer out.~init();
        line = range.start_line;
        while (line <= range.end_line) : (line += 1) {
            const sp = _.doc.lineSpan(line);
            const ltxt = txt[sp.start..sp.end];
            const trailing = txt[sp.end..sp.end_with_nl];
            let ws: usize = 0;
            while (ws < ltxt.len && isSpaceByte(ltxt[ws])) { ws += 1; } if (uncomment) {
                if (ltxt.len - ws >= prefix.len && std.mem.eql(u8, ltxt[ws .. ws + prefix.len], prefix)) {
                    out.appendSlice(ltxt[0..ws])?;
                    out.appendSlice(ltxt[ws + prefix.len ..])?;
                } else { out.appendSlice(ltxt)?; }
            } else {
                out.appendSlice(ltxt[0..ws])?;
                out.appendSlice(prefix)?;
                out.appendSlice(ltxt[ws..])?;
            }
            out.appendSlice(trailing)?;
        }
        const delta = _.commit(writer, _.doc.revVal(), DocEdit.replaceRange(Selection{ anchor: block_start, caret: block_end }, out.asSlice()))? ?? return null;
        _.panes.buf[idx].selection = Selection{ anchor: delta.at, caret: delta.at + delta.inserted_len };
        return delta;
    }
    /// Duplicates all lines touched by `writer`'s selection immediately below them.
    fn duplicateLines(*_, writer: Owner): DocEditDelta?!RaiiColError {
        const idx = _.findPaneIndex(writer) ?? return null;
        const range = _.selectedLineRange(_.panes.buf[idx].selection);
        const block_start = _.doc.lineSpan(range.start_line).start;
        const last_sp = _.doc.lineSpan(range.end_line);
        const txt = _.doc.textSlice();
        let ins = OwnedBytes.init(_.alloc);
        defer ins.~init();
        const had_nl = last_sp.end_with_nl > last_sp.end;
        if (!had_nl) ins.appendByte('\n')?;
        ins.appendSlice(txt[block_start..last_sp.end])?;
        if (had_nl) ins.appendSlice(txt[last_sp.end..last_sp.end_with_nl])?;
        return _.commit(writer, _.doc.revVal(), DocEdit.insert(last_sp.end_with_nl, ins.asSlice()));
    }
    fn undo(*_, writer: Owner): DocEditDelta?!RaiiColError { return _.commit(writer, _.doc.revVal(), DocEdit.undo()); }
    fn redo(*_, writer: Owner): DocEditDelta?!RaiiColError { return _.commit(writer, _.doc.revVal(), DocEdit.redo()); }
    /// Searches forward from `from_offset` (wrapping once to 0 if not found) for `query`.
    fn findNext(query: []const u8, from_offset: usize, case_sensitive: bool): FindMatch? {
        if (query.len == 0) return null;
        const txt = _.doc.textSlice();
        if (query.len > txt.len) return null;
        const start = if (from_offset > txt.len) 0 else from_offset;
        if (pos := findSubstring(txt, query, start, txt.len, case_sensitive)) {
            return FindMatch{ start: pos, end: pos + query.len, line: _.doc.offsetToLineCol(pos).line };
        }
        if (start > 0) {
            const wrap_end = if (start + query.len - 1 < txt.len) (start + query.len - 1) else txt.len;
            if (pos := findSubstring(txt, query, 0, wrap_end, case_sensitive)) {
                return FindMatch{ start: pos, end: pos + query.len, line: _.doc.offsetToLineCol(pos).line };
            }
        }
        return null;
    }
    /// Replaces all occurrences of `query` with `replacement` in one atomic undoable edit.
    fn replaceAll(*_, writer: Owner, query: []const u8, replacement: []const u8, case_sensitive: bool): usize ! RaiiColError {
        if (query.len == 0) return 0;
        if (_.findPaneIndex(writer) == null) return 0;
        const txt = _.doc.textSlice();
        let out = OwnedBytes.init(_.alloc);
        defer out.~init();
        let pos: usize = 0;
        let count: usize = 0;
        while (pos < txt.len) {
            if (found := findSubstring(txt, query, pos, txt.len, case_sensitive)) {
                out.appendSlice(txt[pos..found])?;
                out.appendSlice(replacement)?;
                pos = found + query.len;
                count += 1;
            } else {
                out.appendSlice(txt[pos..])?;
                break;
            }
        }
        if (count == 0) return 0;
        * = _.commit(writer, _.doc.revVal(), DocEdit.replaceRange(Selection{ anchor: 0, caret: txt.len }, out.asSlice()))?;
        return count;
    }
    fn deinit(*_) {
        _.doc.deinit();
        _.panes.deinit();
        _.lifetimes.deinit();
        _.highlights.deinit();
        _.preedit.deinit();
    }
    ~init() { _.deinit(); }
}

fn asciiLower(b: u8): u8 { return if (b >= 'A' && b <= 'Z') (b + 32) else b; }

fn findSubstring(haystack: []const u8, needle: []const u8, start_idx: usize, end_idx: usize, case_sensitive: bool): usize? {
    if (needle.len == 0 || end_idx < start_idx || end_idx - start_idx < needle.len) return null;
    if (case_sensitive) {
        if (rel := std.mem.indexOf(u8, haystack[start_idx..end_idx], needle)) return start_idx + rel;
        return null;
    }
    const last = end_idx - needle.len;
    let i: usize = start_idx;
    while (i <= last) : (i += 1) {
        let j: usize = 0;
        let ok = true;
        while (j < needle.len) : (j += 1) {
            if (asciiLower(haystack[i + j]) != asciiLower(needle[j])) {
                ok = false;
                break;
            }
        }
        if (ok) return i;
    }
    return null;
}
