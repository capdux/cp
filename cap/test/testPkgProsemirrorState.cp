import {
    Mark,
    MarkSet,
    markSetHas,
    docFromText,
    docTextSlice,
    textSelectionCreate,
    nodeSelectionCreate,
    allSelectionCreate,
    selectionFrom,
    selectionTo,
    selectionEmpty,
    selectionEq,
    selectionGetBookmark,
    bookmarkMap,
    bookmarkResolve,
    selectionToJSON,
    selectionFromJSON,
    createKeyRegistry,
    createPluginKey,
    PluginHooks,
    Plugin,
    createPlugin,
    trSetSelection,
    trSelectionSet,
    trAddStoredMark,
    trRemoveStoredMark,
    trStoredMarksSet,
    trInsertText,
    trDeleteSelection,
    trSetMeta,
    trGetMeta,
    trIsGeneric,
    trScrollIntoView,
    EditorStateConfig,
    createEditorState,
    stateTr,
    applyTransaction,
    applyState,
    reconfigureState,
    getPluginByKey,
    getPluginState,
    stateToJSON,
    stateFromJSON,
} from "prosemirror-state";
const std = @import("std");

fn counterInit(): i64 { return 10; }
fn counterApply(prev: i64, docLen: usize, steps: usize): i64 {
    * = docLen;
    return prev + (steps as i64);
}
fn blockLargeTx(docLen: usize, steps: usize, hasMeta: bool): bool {
    * = steps;
    * = hasMeta;
    return docLen <= 32;
}
fn appendExclamation(docLen: usize, newSteps: usize): string? {
    * = newSteps;
    if (docLen == 11) return "!";
    return null;
}

fn main(): !void {
    // 1. Selections & bookmarks & JSON
    const doc = docFromText("hello world");
    const sel = textSelectionCreate(&doc, 6, 11);
    if (selectionFrom(sel) != 6 || selectionTo(sel) != 11 || selectionEmpty(sel)) return error.BadTextSel;
    const bm = selectionGetBookmark(sel);
    const mappedBm = bookmarkMap(bm, 0, 0, 3);
    const doc2 = docFromText("+++hello world");
    const resolved = bookmarkResolve(mappedBm, &doc2);
    if (selectionFrom(resolved) != 9 || selectionTo(resolved) != 14) return error.BadBookmarkMap;

    const allSel = allSelectionCreate(&doc);
    const allJson = selectionToJSON(allSel);
    const allBack = try selectionFromJSON(&doc, allJson);
    if (!selectionEq(allSel, allBack)) return error.BadAllJson;

    const nodeSel = nodeSelectionCreate(&doc, 2);
    if (selectionTo(nodeSel) != 3) return error.BadNodeSel;

    // 2. Plugin keys & EditorState
    let reg = createKeyRegistry();
    const k1 = createPluginKey(&reg, "counter");
    const k2 = createPluginKey(&reg, "counter");
    if (k1.id != 0 || k2.id != 1) return error.BadPluginKeyIds;

    const pCounter = createPlugin(k1, PluginHooks { initVal: counterInit, applyVal: counterApply });
    const pFilter = createPlugin(k2, PluginHooks { filterTx: blockLargeTx, appendStepText: appendExclamation });

    let cfg = EditorStateConfig { doc: docFromText("hello"), pluginCount: 2 };
    cfg.plugins[0] = pCounter;
    cfg.plugins[1] = pFilter;
    let state = try createEditorState(cfg);
    if (getPluginState(&state, k1).? != 10) return error.BadInitPluginState;
    if (getPluginByKey(&state, k2) == null) return error.MissingPlugin;

    // 3. Transaction insert + appendTransaction trigger (5 + 6 = 11 -> appends "!")
    let tr = stateTr(&state, 1000);
    if (!trIsGeneric(&tr)) return error.ExpectedGenericTr;
    trInsertText(&tr, " world", 5, 5);
    trScrollIntoView(&tr);
    trSetMeta(&tr, "uiEvent", "input", 1);
    if (trIsGeneric(&tr)) return error.ExpectedNonGenericTr;
    if (!std.mem.eql(u8, trGetMeta(&tr, "uiEvent").?.strVal, "input")) return error.BadMeta;

    const applyRes = try applyTransaction(&state, &tr);
    if (applyRes.filtered || applyRes.appliedCount != 2) return error.BadAppendTxCount;
    state = applyRes.state;
    if (!std.mem.eql(u8, docTextSlice(&state.doc), "hello world!")) return error.BadAppendedDoc;
    if (state.scrollToSelection != 1) return error.BadScrollCount;
    if (getPluginState(&state, k1).? != 12) return error.BadUpdatedPluginState;

    // 4. FilterTransaction blocks oversized doc (> 32 bytes)
    let bigTr = stateTr(&state, 2000);
    trInsertText(&bigTr, "012345678901234567890123456789", 0, 0);
    const blocked = try applyTransaction(&state, &bigTr);
    if (!blocked.filtered || blocked.appliedCount != 0) return error.ExpectedFiltered;

    // 5. Stored marks + selection update + deleteSelection
    let trMarks = stateTr(&state, 3000);
    try trSetSelection(&trMarks, textSelectionCreate(&trMarks.doc, 0, 0));
    if (!trSelectionSet(&trMarks)) return error.ExpectedSelSet;
    trAddStoredMark(&trMarks, Mark { kind: "strong", attrs: "" });
    trAddStoredMark(&trMarks, Mark { kind: "em", attrs: "" });
    trRemoveStoredMark(&trMarks, "em");
    if (!trStoredMarksSet(&trMarks)) return error.ExpectedMarksSet;
    state = try applyState(&state, &trMarks);
    if (!state.hasStoredMarks || !markSetHas(state.storedMarks, "strong") || markSetHas(state.storedMarks, "em")) {
        return error.BadStoredMarks;
    }

    let trDel = stateTr(&state, 4000);
    try trSetSelection(&trDel, textSelectionCreate(&trDel.doc, 5, 12));
    trDeleteSelection(&trDel);
    state = try applyState(&state, &trDel);
    if (!std.mem.eql(u8, docTextSlice(&state.doc), "hello")) return error.BadDeleteSel;

    // 6. Reconfigure preserves existing plugin state & JSON round-trip
    const onlyCounter: [1]Plugin = [pCounter];
    const reconf = try reconfigureState(&state, &onlyCounter);
    if (reconf.pluginCount != 1 || getPluginState(&reconf, k1).? != 13) return error.BadReconfigure;

    const json = stateToJSON(&reconf);
    const restored = try stateFromJSON(json, &onlyCounter);
    if (!std.mem.eql(u8, docTextSlice(&restored.doc), "hello")) return error.BadJsonRoundtrip;
}
