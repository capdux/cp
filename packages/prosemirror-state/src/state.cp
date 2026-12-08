const std = @import("std");
import {
    DocNode,
    MarkSet,
    Selection,
    SelectionJSON,
    docFromText,
    docEq,
    docTextSlice,
    selectionAtStart,
    selectionCursor,
    selectionToJSON,
    selectionFromJSON,
} from "./selection";
import {
    MAX_PLUGINS,
    Plugin,
    PluginKey,
    PluginStateSlot,
    pluginKeyEq,
} from "./plugin";
import {
    Transaction,
    createTransaction,
    trSelection,
    trScrolledIntoView,
    trSetMeta,
    trInsertText,
} from "./transaction";

pub struct EditorStateConfig {
    doc: DocNode? = null,
    selection: Selection? = null,
    hasStoredMarks: bool = false,
    storedMarks: MarkSet = MarkSet {},
    plugins: [MAX_PLUGINS]Plugin = [Plugin {}; MAX_PLUGINS],
    pluginCount: usize = 0,
}

pub struct EditorState {
    doc: DocNode = DocNode {},
    selection: Selection = Selection {},
    hasStoredMarks: bool = false,
    storedMarks: MarkSet = MarkSet {},
    scrollToSelection: usize = 0,
    plugins: [MAX_PLUGINS]Plugin = [Plugin {}; MAX_PLUGINS],
    pluginCount: usize = 0,
    pluginStates: [MAX_PLUGINS]PluginStateSlot = [PluginStateSlot {}; MAX_PLUGINS],
}

pub struct ApplyResult {
    state: EditorState = EditorState {},
    appliedCount: usize = 0,
    filtered: bool = false,
}

pub fn createEditorState(config: EditorStateConfig): !EditorState {
    let i: usize = 0;
    while (i < config.pluginCount) : (i += 1) {
        let j: usize = i + 1;
        while (j < config.pluginCount) : (j += 1) {
            if (pluginKeyEq(config.plugins[i].key, config.plugins[j].key)) {
                return error.DuplicatePluginKey;
            }
        }
    }
    const doc = config.doc orelse docFromText("");
    const sel = config.selection orelse selectionAtStart(&doc);
    let st = EditorState {
        doc: doc,
        selection: sel,
        hasStoredMarks: config.hasStoredMarks,
        storedMarks: config.storedMarks,
        scrollToSelection: 0,
        plugins: config.plugins,
        pluginCount: config.pluginCount,
    };
    i = 0;
    while (i < st.pluginCount) : (i += 1) {
        const p = st.plugins[i];
        let initV: i64 = 0;
        if (initFn := p.hooks.initVal) { initV = initFn(); }
        st.pluginStates[i] = PluginStateSlot { key: p.key, intVal: initV, active: true };
    }
    return st;
}

pub fn stateTr(state: *const EditorState, timeMs: i64): Transaction {
    return createTransaction(state.doc, state.selection, state.hasStoredMarks, state.storedMarks, timeMs);
}

pub fn filterTransaction(state: *const EditorState, tr: *const Transaction, ignoreIdx: usize?): bool {
    let i: usize = 0;
    while (i < state.pluginCount) : (i += 1) {
        if (ig := ignoreIdx) {
            if (ig == i) continue;
        }
        if (flt := state.plugins[i].hooks.filterTx) {
            if (!flt(tr.doc.len, tr.stepCount, tr.metaCount > 0)) return false;
        }
    }
    return true;
}

pub fn applyInner(state: *const EditorState, tr: *Transaction): !EditorState {
    if (!docEq(&tr.before, &state.doc)) return error.MismatchedTransaction;
    const nextSel = trSelection(tr);
    const keepMarks = selectionCursor(nextSel) != null && tr.hasStoredMarks;
    let next = EditorState {
        doc: tr.doc,
        selection: nextSel,
        hasStoredMarks: keepMarks,
        storedMarks: if (keepMarks) tr.storedMarks else MarkSet {},
        scrollToSelection: if (trScrolledIntoView(tr)) state.scrollToSelection + 1 else state.scrollToSelection,
        plugins: state.plugins,
        pluginCount: state.pluginCount,
        pluginStates: state.pluginStates,
    };
    let i: usize = 0;
    while (i < next.pluginCount) : (i += 1) {
        if (applyFn := next.plugins[i].hooks.applyVal) {
            next.pluginStates[i].intVal = applyFn(state.pluginStates[i].intVal, tr.doc.len, tr.stepCount);
        }
    }
    return next;
}

pub fn applyTransaction(state: *const EditorState, rootTr: *Transaction): !ApplyResult {
    if (!filterTransaction(state, rootTr, null)) {
        return ApplyResult { state: state.*, appliedCount: 0, filtered: true };
    }
    let curState = try applyInner(state, rootTr);
    let applied: usize = 1;
    let seen: [MAX_PLUGINS]usize = [0; MAX_PLUGINS];

    let round: usize = 0;
    while (round < 8) : (round += 1) {
        let haveNew = false;
        let i: usize = 0;
        while (i < curState.pluginCount) : (i += 1) {
            if (appendFn := curState.plugins[i].hooks.appendStepText) {
                if (seen[i] < applied) {
                    const extraText = appendFn(curState.doc.len, applied - seen[i]);
                    seen[i] = applied;
                    if (txt := extraText) {
                        let extraTr = stateTr(&curState, rootTr.time);
                        trInsertText(&extraTr, txt, curState.doc.len, curState.doc.len);
                        trSetMeta(&extraTr, "appendedTransaction", "1", 1);
                        if (filterTransaction(&curState, &extraTr, i)) {
                            curState = try applyInner(&curState, &extraTr);
                            applied += 1;
                            haveNew = true;
                        }
                    }
                }
            }
        }
        if (!haveNew) break;
    }
    return ApplyResult { state: curState, appliedCount: applied, filtered: false };
}

pub fn applyState(state: *const EditorState, tr: *Transaction): !EditorState {
    const res = try applyTransaction(state, tr);
    return res.state;
}

pub fn reconfigureState(state: *const EditorState, newPlugins: []const Plugin): !EditorState {
    if (newPlugins.len > MAX_PLUGINS) return error.TooManyPlugins;
    let cfg = EditorStateConfig {
        doc: state.doc,
        selection: state.selection,
        hasStoredMarks: state.hasStoredMarks,
        storedMarks: state.storedMarks,
        pluginCount: newPlugins.len,
    };
    let i: usize = 0;
    while (i < newPlugins.len) : (i += 1) { cfg.plugins[i] = newPlugins[i]; }
    let next = try createEditorState(cfg);
    // Preserve state slots for plugins present in both old and new sets
    i = 0;
    while (i < next.pluginCount) : (i += 1) {
        let j: usize = 0;
        while (j < state.pluginCount) : (j += 1) {
            if (pluginKeyEq(next.plugins[i].key, state.plugins[j].key)) {
                next.pluginStates[i] = state.pluginStates[j];
                break;
            }
        }
    }
    return next;
}

pub fn getPluginByKey(state: *const EditorState, key: PluginKey): Plugin? {
    let i: usize = 0;
    while (i < state.pluginCount) : (i += 1) {
        if (pluginKeyEq(state.plugins[i].key, key)) return state.plugins[i];
    }
    return null;
}

pub fn getPluginState(state: *const EditorState, key: PluginKey): i64? {
    let i: usize = 0;
    while (i < state.pluginCount) : (i += 1) {
        if (pluginKeyEq(state.plugins[i].key, key) && state.pluginStates[i].active) {
            return state.pluginStates[i].intVal;
        }
    }
    return null;
}

pub struct EditorStateJSON {
    docText: string = "",
    selection: SelectionJSON = SelectionJSON {},
    hasStoredMarks: bool = false,
    storedMarks: MarkSet = MarkSet {},
}

pub fn stateToJSON(state: *const EditorState): EditorStateJSON {
    return EditorStateJSON {
        docText: docTextSlice(&state.doc),
        selection: selectionToJSON(state.selection),
        hasStoredMarks: state.hasStoredMarks,
        storedMarks: state.storedMarks,
    };
}

pub fn stateFromJSON(json: EditorStateJSON, plugins: []const Plugin): !EditorState {
    if (plugins.len > MAX_PLUGINS) return error.TooManyPlugins;
    const doc = docFromText(json.docText);
    const sel = try selectionFromJSON(&doc, json.selection);
    let cfg = EditorStateConfig {
        doc: doc,
        selection: sel,
        hasStoredMarks: json.hasStoredMarks,
        storedMarks: json.storedMarks,
        pluginCount: plugins.len,
    };
    let i: usize = 0;
    while (i < plugins.len) : (i += 1) { cfg.plugins[i] = plugins[i]; }
    return createEditorState(cfg);
}
