const std = @import("std");

pub const MAX_MARKS: usize = 16;
pub const MAX_DOC_LEN: usize = 512;
pub const MAX_NODES: usize = 64;
pub const MAX_RANGES: usize = 16;
pub const MAX_JSON_IDS: usize = 16;

pub struct Mark {
    kind: string = "",
    attrs: string = "",
}

pub struct MarkSet {
    items: [MAX_MARKS]Mark = [Mark {}; MAX_MARKS],
    len: usize = 0,
}

pub fn markEq(a: Mark, b: Mark): bool {
    return std.mem.eql(u8, a.kind, b.kind) && std.mem.eql(u8, a.attrs, b.attrs);
}

pub fn markSetHas(set: MarkSet, kind: string): bool {
    let i: usize = 0;
    while (i < set.len) : (i += 1) {
        if (std.mem.eql(u8, set.items[i].kind, kind)) return true;
    }
    return false;
}

pub fn markSetSame(a: MarkSet, b: MarkSet): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!markEq(a.items[i], b.items[i])) return false;
    }
    return true;
}

pub fn markSetAdd(set: MarkSet, mark: Mark): MarkSet {
    let res = MarkSet { items: set.items, len: set.len };
    let i: usize = 0;
    while (i < res.len) : (i += 1) {
        if (std.mem.eql(u8, res.items[i].kind, mark.kind)) {
            res.items[i] = mark;
            return res;
        }
    }
    if (res.len < MAX_MARKS) {
        res.items[res.len] = mark;
        res.len += 1;
    }
    return res;
}

pub fn markSetRemove(set: MarkSet, kind: string): MarkSet {
    let res = MarkSet {};
    let i: usize = 0;
    while (i < set.len) : (i += 1) {
        if (!std.mem.eql(u8, set.items[i].kind, kind)) {
            res.items[res.len] = set.items[i];
            res.len += 1;
        }
    }
    return res;
}

pub struct DocNode {
    nodeType: string = "doc",
    text: [MAX_DOC_LEN]u8 = [0; MAX_DOC_LEN],
    len: usize = 0,
    isTextblock: bool = true,
    isSelectable: bool = false,
    isAtom: bool = false,
    marks: MarkSet = MarkSet {},
}

pub fn docFromText(text: string): DocNode {
    let d = DocNode { nodeType: "doc", isTextblock: true };
    const n = if (text.len > MAX_DOC_LEN) MAX_DOC_LEN else text.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { d.text[i] = text[i]; }
    d.len = n;
    return d;
}

pub fn docTextSlice(doc: *const DocNode): string {
    return doc.text[0..doc.len];
}

pub fn docEq(a: *const DocNode, b: *const DocNode): bool {
    if (a.len != b.len || !std.mem.eql(u8, a.nodeType, b.nodeType)) return false;
    return std.mem.eql(u8, a.text[0..a.len], b.text[0..b.len]);
}

pub fn docReplaceText(doc: DocNode, fromPos: usize, toPos: usize, replacement: string): DocNode {
    const f = if (fromPos > doc.len) doc.len else fromPos;
    const t = if (toPos > doc.len) doc.len else (if (toPos < f) f else toPos);
    let out = DocNode {
        nodeType: doc.nodeType,
        isTextblock: doc.isTextblock,
        isSelectable: doc.isSelectable,
        isAtom: doc.isAtom,
        marks: doc.marks,
    };
    let pos: usize = 0;
    let i: usize = 0;
    while (i < f && pos < MAX_DOC_LEN) : (i += 1) { out.text[pos] = doc.text[i]; pos += 1; }
    i = 0;
    while (i < replacement.len && pos < MAX_DOC_LEN) : (i += 1) { out.text[pos] = replacement[i]; pos += 1; }
    i = t;
    while (i < doc.len && pos < MAX_DOC_LEN) : (i += 1) { out.text[pos] = doc.text[i]; pos += 1; }
    out.len = pos;
    return out;
}

pub struct ResolvedPos {
    pos: usize = 0,
    depth: usize = 0,
    parentOffset: usize = 0,
    docLen: usize = 0,
    inTextblock: bool = true,
}

pub fn resolvePos(doc: *const DocNode, pos: usize): ResolvedPos {
    const clamped = if (pos > doc.len) doc.len else pos;
    return ResolvedPos {
        pos: clamped,
        depth: if (doc.isTextblock) 1 else 0,
        parentOffset: clamped,
        docLen: doc.len,
        inTextblock: doc.isTextblock,
    };
}

pub struct SelectionRange {
    fromPos: usize = 0,
    toPos: usize = 0,
}

pub enum SelectionKind: u8 {
    Text,
    Node,
    All,
}

pub struct SelectionBookmark {
    kind: SelectionKind = .Text,
    anchor: usize = 0,
    head: usize = 0,
}

pub struct Selection {
    kind: SelectionKind = .Text,
    anchor: usize = 0,
    head: usize = 0,
    visible: bool = true,
    ranges: [MAX_RANGES]SelectionRange = [SelectionRange {}; MAX_RANGES],
    rangeCount: usize = 1,
}

pub fn selectionFrom(sel: Selection): usize {
    return if (sel.anchor < sel.head) sel.anchor else sel.head;
}

pub fn selectionTo(sel: Selection): usize {
    return if (sel.anchor > sel.head) sel.anchor else sel.head;
}

pub fn selectionEmpty(sel: Selection): bool {
    return sel.anchor == sel.head;
}

pub fn selectionCursor(sel: Selection): usize? {
    if (sel.kind == .Text && sel.anchor == sel.head) return sel.head;
    return null;
}

pub fn textSelectionCreate(doc: *const DocNode, anchor: usize, head: usize): Selection {
    const a = if (anchor > doc.len) doc.len else anchor;
    const h = if (head > doc.len) doc.len else head;
    const lo = if (a < h) a else h;
    const hi = if (a > h) a else h;
    let sel = Selection { kind: .Text, anchor: a, head: h, visible: true, rangeCount: 1 };
    sel.ranges[0] = SelectionRange { fromPos: lo, toPos: hi };
    return sel;
}

pub fn textSelectionBetween(doc: *const DocNode, anchor: usize, head: usize, bias: i8): Selection {
    const dPos: i8 = if (head < anchor) -1 else 1;
    const effBias = if (bias == 0) dPos else bias;
    * = effBias;
    return textSelectionCreate(doc, anchor, head);
}

pub fn nodeSelectionCreate(doc: *const DocNode, pos: usize): Selection {
    const p = if (pos > doc.len) doc.len else pos;
    const endPos = if (p < doc.len) p + 1 else p;
    let sel = Selection { kind: .Node, anchor: p, head: endPos, visible: false, rangeCount: 1 };
    sel.ranges[0] = SelectionRange { fromPos: p, toPos: endPos };
    return sel;
}

pub fn isNodeSelectable(node: *const DocNode): bool {
    return !node.isTextblock && (node.isSelectable || node.isAtom);
}

pub fn allSelectionCreate(doc: *const DocNode): Selection {
    let sel = Selection { kind: .All, anchor: 0, head: doc.len, visible: true, rangeCount: 1 };
    sel.ranges[0] = SelectionRange { fromPos: 0, toPos: doc.len };
    return sel;
}

pub fn selectionAtStart(doc: *const DocNode): Selection {
    return textSelectionCreate(doc, 0, 0);
}

pub fn selectionAtEnd(doc: *const DocNode): Selection {
    return textSelectionCreate(doc, doc.len, doc.len);
}

pub fn selectionNear(doc: *const DocNode, pos: usize, bias: i8): Selection {
    const clamped = if (pos > doc.len) doc.len else pos;
    if (doc.isTextblock) return textSelectionCreate(doc, clamped, clamped);
    if (bias < 0 && clamped > 0) return nodeSelectionCreate(doc, clamped - 1);
    return nodeSelectionCreate(doc, clamped);
}

pub fn selectionFindFrom(doc: *const DocNode, pos: usize, dir: i8, textOnly: bool): Selection? {
    const clamped = if (pos > doc.len) doc.len else pos;
    if (doc.isTextblock) {
        if (dir < 0) return textSelectionCreate(doc, clamped, clamped);
        return textSelectionCreate(doc, clamped, clamped);
    }
    if (textOnly) return null;
    if (dir < 0 && clamped > 0) return nodeSelectionCreate(doc, clamped - 1);
    if (dir > 0 && clamped < doc.len) return nodeSelectionCreate(doc, clamped);
    return null;
}

pub fn selectionEq(a: Selection, b: Selection): bool {
    return a.kind == b.kind && a.anchor == b.anchor && a.head == b.head;
}

pub fn selectionGetBookmark(sel: Selection): SelectionBookmark {
    return SelectionBookmark { kind: sel.kind, anchor: sel.anchor, head: sel.head };
}

pub fn bookmarkResolve(bm: SelectionBookmark, doc: *const DocNode): Selection {
    if (bm.kind == .All) return allSelectionCreate(doc);
    if (bm.kind == .Node) return nodeSelectionCreate(doc, bm.anchor);
    return textSelectionCreate(doc, bm.anchor, bm.head);
}

pub fn selectionMapPos(pos: usize, editFrom: usize, oldLen: usize, newLen: usize, assoc: i8): usize {
    if (pos < editFrom) return pos;
    const editTo = editFrom + oldLen;
    if (pos <= editTo) {
        return if (assoc < 0) editFrom else editFrom + newLen;
    }
    return pos - oldLen + newLen;
}

pub fn bookmarkMap(bm: SelectionBookmark, editFrom: usize, oldLen: usize, newLen: usize): SelectionBookmark {
    if (bm.kind == .All) return bm;
    if (bm.kind == .Node) {
        const nextAnchor = selectionMapPos(bm.anchor, editFrom, oldLen, newLen, 1);
        return SelectionBookmark { kind: .Node, anchor: nextAnchor, head: nextAnchor + 1 };
    }
    return SelectionBookmark {
        kind: .Text,
        anchor: selectionMapPos(bm.anchor, editFrom, oldLen, newLen, 1),
        head: selectionMapPos(bm.head, editFrom, oldLen, newLen, 1),
    };
}

pub fn selectionMap(sel: Selection, doc: *const DocNode, editFrom: usize, oldLen: usize, newLen: usize): Selection {
    if (sel.kind == .All) return allSelectionCreate(doc);
    const bm = bookmarkMap(selectionGetBookmark(sel), editFrom, oldLen, newLen);
    return bookmarkResolve(bm, doc);
}

pub struct SelectionJSON {
    kind: string = "text",
    anchor: usize = 0,
    head: usize = 0,
}

pub fn selectionToJSON(sel: Selection): SelectionJSON {
    if (sel.kind == .All) return SelectionJSON { kind: "all", anchor: 0, head: 0 };
    if (sel.kind == .Node) return SelectionJSON { kind: "node", anchor: sel.anchor, head: sel.anchor };
    return SelectionJSON { kind: "text", anchor: sel.anchor, head: sel.head };
}

pub fn selectionFromJSON(doc: *const DocNode, json: SelectionJSON): !Selection {
    if (std.mem.eql(u8, json.kind, "text")) return textSelectionCreate(doc, json.anchor, json.head);
    if (std.mem.eql(u8, json.kind, "node")) return nodeSelectionCreate(doc, json.anchor);
    if (std.mem.eql(u8, json.kind, "all")) return allSelectionCreate(doc);
    return error.InvalidSelectionJSON;
}
