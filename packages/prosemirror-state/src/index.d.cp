// Type definitions for CP

export class Mark {
    kind: string,
    attrs: string,
}

export class MarkSet {
    items: [MAX_MARKS]Mark,
    len: usize,
}

export fn markEq(a: Mark, b: Mark): bool;
export fn markSetHas(set: MarkSet, kind: string): bool;
export fn markSetSame(a: MarkSet, b: MarkSet): bool;
export fn markSetAdd(set: MarkSet, mark: Mark): MarkSet;
export fn markSetRemove(set: MarkSet, kind: string): MarkSet;
export class DocNode {
    nodeType: string,
    text: [MAX_DOC_LEN]u8,
    len: usize,
    isTextblock: bool,
    isSelectable: bool,
    isAtom: bool,
    marks: MarkSet,
}

export fn docFromText(text: string): DocNode;
export fn docTextSlice(doc: &DocNode): string;
export fn docEq(a: &DocNode, b: &DocNode): bool;
export fn docReplaceText(doc: DocNode, fromPos: usize, toPos: usize, replacement: string): DocNode;
export class ResolvedPos {
    pos: usize,
    depth: usize,
    parentOffset: usize,
    docLen: usize,
    inTextblock: bool,
}

export fn resolvePos(doc: &DocNode, pos: usize): ResolvedPos;
export class SelectionRange {
    fromPos: usize,
    toPos: usize,
}

export enum SelectionKind {
    Text,
    Node,
    All
}

export class SelectionBookmark {
    kind: SelectionKind,
    anchor: usize,
    head: usize,
}

export class Selection {
    kind: SelectionKind,
    anchor: usize,
    head: usize,
    visible: bool,
    ranges: [MAX_RANGES]SelectionRange,
    rangeCount: usize,
}

export fn selectionFrom(sel: Selection): usize;
export fn selectionTo(sel: Selection): usize;
export fn selectionEmpty(sel: Selection): bool;
export fn selectionCursor(sel: Selection): usize?;
export fn textSelectionCreate(doc: &DocNode, anchor: usize, head: usize): Selection;
export fn textSelectionBetween(doc: &DocNode, anchor: usize, head: usize, bias: i8): Selection;
export fn nodeSelectionCreate(doc: &DocNode, pos: usize): Selection;
export fn isNodeSelectable(node: &DocNode): bool;
export fn allSelectionCreate(doc: &DocNode): Selection;
export fn selectionAtStart(doc: &DocNode): Selection;
export fn selectionAtEnd(doc: &DocNode): Selection;
export fn selectionNear(doc: &DocNode, pos: usize, bias: i8): Selection;
export fn selectionFindFrom(doc: &DocNode, pos: usize, dir: i8, textOnly: bool): Selection?;
export fn selectionEq(a: Selection, b: Selection): bool;
export fn selectionGetBookmark(sel: Selection): SelectionBookmark;
export fn bookmarkResolve(bm: SelectionBookmark, doc: &DocNode): Selection;
export fn selectionMapPos(pos: usize, editFrom: usize, oldLen: usize, newLen: usize, assoc: i8): usize;
export fn bookmarkMap(bm: SelectionBookmark, editFrom: usize, oldLen: usize, newLen: usize): SelectionBookmark;
export fn selectionMap(sel: Selection, doc: &DocNode, editFrom: usize, oldLen: usize, newLen: usize): Selection;
export class SelectionJSON {
    kind: string,
    anchor: usize,
    head: usize,
}

export fn selectionToJSON(sel: Selection): SelectionJSON;
export fn selectionFromJSON(doc: &DocNode, json: SelectionJSON): !Selection;
export class PluginKey {
    name: string,
    id: u32,
}

export class PluginKeyEntry {
    name: string,
    counter: u32,
}

export class PluginKeyRegistry {
    entries: [MAX_KEY_REGISTRY]PluginKeyEntry,
    len: usize,
}

export fn createKeyRegistry(): PluginKeyRegistry;
export fn createPluginKey(reg: &mut PluginKeyRegistry, name: string): PluginKey;
export fn pluginKeyEq(a: PluginKey, b: PluginKey): bool;
export class PluginStateSlot {
    key: PluginKey,
    intVal: i64,
    strVal: string,
    active: bool,
}

export class PluginHooks {
    initVal: (&() => i64)?,
    applyVal: (&(i64, usize, usize) => i64)?,
    filterTx: (&(usize, usize, bool) => bool)?,
    appendStepText: (&(usize, usize) => string?)?,
}

export class Plugin {
    key: PluginKey,
    hooks: PluginHooks,
    editable: bool,
    active: bool,
}

export fn createPlugin(key: PluginKey, hooks: PluginHooks): Plugin;
export class StepRecord {
    editFrom: usize,
    oldLen: usize,
    newLen: usize,
}

export class MetaEntry {
    name: string,
    strVal: string,
    intVal: i64,
    active: bool,
}

export class Transaction {
    before: DocNode,
    doc: DocNode,
    time: i64,
    curSelection: Selection,
    curSelectionFor: usize,
    updated: u8,
    hasStoredMarks: bool,
    storedMarks: MarkSet,
    steps: [MAX_STEPS]StepRecord,
    stepCount: usize,
    meta: [MAX_META]MetaEntry,
    metaCount: usize,
}

export fn createTransaction(doc: DocNode, selection: Selection, hasStoredMarks: bool, storedMarks: MarkSet, timeMs: i64): Transaction;
export fn trSelection(tr: &mut Transaction): Selection;
export fn trSetSelection(tr: &mut Transaction, sel: Selection): !void;
export fn trSelectionSet(tr: &Transaction): bool;
export fn trSetStoredMarks(tr: &mut Transaction, marks: MarkSet?);
export fn trEnsureMarks(tr: &mut Transaction, marks: MarkSet);
export fn trAddStoredMark(tr: &mut Transaction, mark: Mark);
export fn trRemoveStoredMark(tr: &mut Transaction, kind: string);
export fn trStoredMarksSet(tr: &Transaction): bool;
export fn trAddStep(tr: &mut Transaction, editFrom: usize, oldLen: usize, newLen: usize, newDoc: DocNode);
export fn trSetTime(tr: &mut Transaction, timeMs: i64);
export fn trReplaceRange(tr: &mut Transaction, fromPos: usize, toPos: usize, text: string);
export fn trDeleteSelection(tr: &mut Transaction);
export fn trInsertText(tr: &mut Transaction, text: string, fromPos: usize?, toPos: usize?);
export fn trSetMeta(tr: &mut Transaction, name: string, strVal: string, intVal: i64);
export fn trGetMeta(tr: &Transaction, name: string): MetaEntry?;
export fn trSetPluginMeta(tr: &mut Transaction, key: PluginKey, strVal: string, intVal: i64);
export fn trIsGeneric(tr: &Transaction): bool;
export fn trScrollIntoView(tr: &mut Transaction);
export fn trScrolledIntoView(tr: &Transaction): bool;
export fn trDocChanged(tr: &Transaction): bool;
export class EditorStateConfig {
    doc: DocNode?,
    selection: Selection?,
    hasStoredMarks: bool,
    storedMarks: MarkSet,
    plugins: [MAX_PLUGINS]Plugin,
    pluginCount: usize,
}

export class EditorState {
    doc: DocNode,
    selection: Selection,
    hasStoredMarks: bool,
    storedMarks: MarkSet,
    scrollToSelection: usize,
    plugins: [MAX_PLUGINS]Plugin,
    pluginCount: usize,
    pluginStates: [MAX_PLUGINS]PluginStateSlot,
}

export class ApplyResult {
    state: EditorState,
    appliedCount: usize,
    filtered: bool,
}

export fn createEditorState(config: EditorStateConfig): !EditorState;
export fn stateTr(state: &EditorState, timeMs: i64): Transaction;
export fn filterTransaction(state: &EditorState, tr: &Transaction, ignoreIdx: usize?): bool;
export fn applyInner(state: &EditorState, tr: &mut Transaction): !EditorState;
export fn applyTransaction(state: &EditorState, rootTr: &mut Transaction): !ApplyResult;
export fn applyState(state: &EditorState, tr: &mut Transaction): !EditorState;
export fn reconfigureState(state: &EditorState, newPlugins: &[]Plugin): !EditorState;
export fn getPluginByKey(state: &EditorState, key: PluginKey): Plugin?;
export fn getPluginState(state: &EditorState, key: PluginKey): i64?;
export class EditorStateJSON {
    docText: string,
    selection: SelectionJSON,
    hasStoredMarks: bool,
    storedMarks: MarkSet,
}

export fn stateToJSON(state: &EditorState): EditorStateJSON;
export fn stateFromJSON(json: EditorStateJSON, plugins: &[]Plugin): !EditorState;
