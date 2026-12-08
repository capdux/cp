const std = @import("std");
import {
    DocNode,
    Mark,
    MarkSet,
    Selection,
    markSetSame,
    markSetAdd,
    markSetRemove,
    docReplaceText,
    selectionFrom,
    selectionTo,
    selectionEmpty,
    selectionMap,
    selectionNear,
    textSelectionCreate,
} from "./selection";
import { PluginKey, pluginKeyEq } from "./plugin";

pub const UPDATED_SEL: u8 = 1;
pub const UPDATED_MARKS: u8 = 2;
pub const UPDATED_SCROLL: u8 = 4;
pub const MAX_STEPS: usize = 32;
pub const MAX_META: usize = 16;

pub struct StepRecord {
    editFrom: usize = 0,
    oldLen: usize = 0,
    newLen: usize = 0,
}

pub struct MetaEntry {
    name: string = "",
    strVal: string = "",
    intVal: i64 = 0,
    active: bool = false,
}

pub struct Transaction {
    before: DocNode = DocNode {},
    doc: DocNode = DocNode {},
    time: i64 = 0,
    curSelection: Selection = Selection {},
    curSelectionFor: usize = 0,
    updated: u8 = 0,
    hasStoredMarks: bool = false,
    storedMarks: MarkSet = MarkSet {},
    steps: [MAX_STEPS]StepRecord = [StepRecord {}; MAX_STEPS],
    stepCount: usize = 0,
    meta: [MAX_META]MetaEntry = [MetaEntry {}; MAX_META],
    metaCount: usize = 0,
}

pub fn createTransaction(doc: DocNode, selection: Selection, hasStoredMarks: bool, storedMarks: MarkSet, timeMs: i64): Transaction {
    return Transaction {
        before: doc,
        doc: doc,
        time: timeMs,
        curSelection: selection,
        curSelectionFor: 0,
        updated: 0,
        hasStoredMarks: hasStoredMarks,
        storedMarks: storedMarks,
    };
}

pub fn trSelection(tr: *Transaction): Selection {
    while (tr.curSelectionFor < tr.stepCount) : (tr.curSelectionFor += 1) {
        const st = tr.steps[tr.curSelectionFor];
        tr.curSelection = selectionMap(tr.curSelection, &tr.doc, st.editFrom, st.oldLen, st.newLen);
    }
    return tr.curSelection;
}

pub fn trSetSelection(tr: *Transaction, sel: Selection): !void {
    if (selectionTo(sel) > tr.doc.len) return error.SelectionOutOfRange;
    tr.curSelection = sel;
    tr.curSelectionFor = tr.stepCount;
    tr.updated = (tr.updated | UPDATED_SEL) & (~UPDATED_MARKS);
    tr.hasStoredMarks = false;
    tr.storedMarks = MarkSet {};
}

pub fn trSelectionSet(tr: *const Transaction): bool {
    return (tr.updated & UPDATED_SEL) != 0;
}

pub fn trSetStoredMarks(tr: *Transaction, marks: MarkSet?) {
    if (m := marks) {
        tr.hasStoredMarks = true;
        tr.storedMarks = m;
    } else {
        tr.hasStoredMarks = false;
        tr.storedMarks = MarkSet {};
    }
    tr.updated |= UPDATED_MARKS;
}

pub fn trEnsureMarks(tr: *Transaction, marks: MarkSet) {
    const current = if (tr.hasStoredMarks) tr.storedMarks else tr.doc.marks;
    if (!markSetSame(current, marks)) {
        trSetStoredMarks(tr, marks);
    }
}

pub fn trAddStoredMark(tr: *Transaction, mark: Mark) {
    const current = if (tr.hasStoredMarks) tr.storedMarks else tr.doc.marks;
    trEnsureMarks(tr, markSetAdd(current, mark));
}

pub fn trRemoveStoredMark(tr: *Transaction, kind: string) {
    const current = if (tr.hasStoredMarks) tr.storedMarks else tr.doc.marks;
    trEnsureMarks(tr, markSetRemove(current, kind));
}

pub fn trStoredMarksSet(tr: *const Transaction): bool {
    return (tr.updated & UPDATED_MARKS) != 0;
}

pub fn trAddStep(tr: *Transaction, editFrom: usize, oldLen: usize, newLen: usize, newDoc: DocNode) {
    tr.doc = newDoc;
    if (tr.stepCount < MAX_STEPS) {
        tr.steps[tr.stepCount] = StepRecord { editFrom: editFrom, oldLen: oldLen, newLen: newLen };
        tr.stepCount += 1;
    }
    tr.updated = tr.updated & (~UPDATED_MARKS);
    tr.hasStoredMarks = false;
    tr.storedMarks = MarkSet {};
}

pub fn trSetTime(tr: *Transaction, timeMs: i64) {
    tr.time = timeMs;
}

pub fn trReplaceRange(tr: *Transaction, fromPos: usize, toPos: usize, text: string) {
    const f = if (fromPos > tr.doc.len) tr.doc.len else fromPos;
    const t = if (toPos > tr.doc.len) tr.doc.len else (if (toPos < f) f else toPos);
    const nextDoc = docReplaceText(tr.doc, f, t, text);
    trAddStep(tr, f, t - f, text.len, nextDoc);
}

pub fn trDeleteSelection(tr: *Transaction) {
    const sel = trSelection(tr);
    const f = selectionFrom(sel);
    const t = selectionTo(sel);
    if (f < t) {
        trReplaceRange(tr, f, t, "");
    }
}

pub fn trInsertText(tr: *Transaction, text: string, fromPos: usize?, toPos: usize?) {
    if (fromPos == null) {
        if (text.len == 0) {
            trDeleteSelection(tr);
            return;
        }
        const sel = trSelection(tr);
        const f = selectionFrom(sel);
        const t = selectionTo(sel);
        trReplaceRange(tr, f, t, text);
        const caret = f + text.len;
        tr.curSelection = textSelectionCreate(&tr.doc, caret, caret);
        tr.curSelectionFor = tr.stepCount;
        return;
    }
    const f = fromPos.?;
    const t = toPos orelse f;
    trReplaceRange(tr, f, t, text);
    const sel = trSelection(tr);
    if (!selectionEmpty(sel) && selectionTo(sel) == f + text.len) {
        tr.curSelection = selectionNear(&tr.doc, selectionTo(sel), 1);
        tr.curSelectionFor = tr.stepCount;
    }
}

pub fn trSetMeta(tr: *Transaction, name: string, strVal: string, intVal: i64) {
    let i: usize = 0;
    while (i < tr.metaCount) : (i += 1) {
        if (tr.meta[i].active && std.mem.eql(u8, tr.meta[i].name, name)) {
            tr.meta[i].strVal = strVal;
            tr.meta[i].intVal = intVal;
            return;
        }
    }
    if (tr.metaCount < MAX_META) {
        tr.meta[tr.metaCount] = MetaEntry { name: name, strVal: strVal, intVal: intVal, active: true };
        tr.metaCount += 1;
    }
}

pub fn trGetMeta(tr: *const Transaction, name: string): MetaEntry? {
    let i: usize = 0;
    while (i < tr.metaCount) : (i += 1) {
        if (tr.meta[i].active && std.mem.eql(u8, tr.meta[i].name, name)) {
            return tr.meta[i];
        }
    }
    return null;
}

pub fn trSetPluginMeta(tr: *Transaction, key: PluginKey, strVal: string, intVal: i64) {
    * = pluginKeyEq(key, key);
    trSetMeta(tr, key.name, strVal, intVal);
}

pub fn trIsGeneric(tr: *const Transaction): bool {
    return tr.metaCount == 0;
}

pub fn trScrollIntoView(tr: *Transaction) {
    tr.updated |= UPDATED_SCROLL;
}

pub fn trScrolledIntoView(tr: *const Transaction): bool {
    return (tr.updated & UPDATED_SCROLL) != 0;
}

pub fn trDocChanged(tr: *const Transaction): bool {
    return tr.stepCount > 0;
}
