const std = @import("std");
import {
    createEditorState,
    EditorStateConfig,
    docFromText,
    textSelectionCreate,
    stateTr,
    trSetSelection,
    selectionFrom,
    selectionTo,
} from "prosemirror-state";
import {
    BrowserInfo,
    EditorView,
    EditorProps,
    Decoration,
    DecorationSpec,
    DecorationSet,
    DOMEvent,
    MutationRecord,
    NodeViewRegistry,
    NodeViewSpec,
    CompositionController,
    MultiLineLayout,
    ScrollContainer,
    ScrollMargin,
    scrollChainIntoView,
    Coords,
    DomRect,
    serializeDomToHtml,
    cleanClipboardHtml,
    wrapClipboardFragment,
    diffDecorationSets,
    buildDecoratedSpans,
    DecorationRangeIndex,
    PluginViewManager,
    PluginViewProps,
    parseBeforeInputType,
    handleBeforeInputAction,
    DragDropController,
    computeDiffScript,
    planSelectionRestore,
    inspectSchemaForView,
    defaultDomTagForNode,
    mapDecorationsForReplace,
    createViewBasicSchema,
} from "prosemirror-view";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Browser detection
    const macSafari = BrowserInfo.detectFromUserAgent(
        "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.0 Safari/605.1.15",
        "MacIntel",
        0,
    );
    if (!macSafari.mac || !macSafari.safari || !macSafari.prefersMetaForShortcuts()) return error.BadBrowserDetect;

    // 2. EditorView init + prosemirror-state integration + DOM/ViewDesc sync
    const doc = docFromText("hello world");
    const sel = textSelectionCreate(&doc, 0, 5);
    const initState = try createEditorState(EditorStateConfig{
        doc: doc,
        selection: sel,
    });
    let view = try EditorView.init(alloc, initState, EditorProps{});
    defer view.deinit();

    view.focus();
    if (!view.hasFocus()) return error.ExpectedFocused;
    if (!std.mem.eql(u8, view.docText(), "hello world")) return error.BadInitialText;

    // 3. Coordinates & posAtCoords round-trip
    const c5 = view.coordsAtPos(5, 1);
    const pRes = view.posAtCoords(c5.left, c5.top);
    if (pRes == null || pRes.?.pos != 5) return error.BadCoordsRoundtrip;

    // 4. Decorations (inline + widget + node) & Mapping via prosemirror-transform
    const dInline = Decoration.inlineDeco(0, 5, DecorationSpec{ className: "hl", style: "color:red" });
    const dWidget = Decoration.widget(5, 42, DecorationSpec{ side: 1, className: "cursor-flag", widgetText: "|" });
    const decoList: [2]Decoration = [dInline, dWidget];
    let dSet = try DecorationSet.create(alloc, &decoList);
    const mappedSet = try mapDecorationsForReplace(alloc, &dSet, 0, 0, 3);
    defer {
        let m = mappedSet;
        m.deinit();
    }
    if (mappedSet.count() != 2) return error.BadMappedDecoCount;
    if (mappedSet.local.items[0].from != 3 || mappedSet.local.items[0].to != 8) return error.BadMappedInlinePos;

    // Attach decorations to view and verify HTML serialization
    try view.setDecorations(dSet);
    const html = try serializeDomToHtml(&view.dom, view.dom.rootId, alloc);
    defer alloc.free(html);
    if (std.mem.indexOf(u8, html, "class=\"hl\"") == null) return error.MissingInlineDecoHtml;
    if (std.mem.indexOf(u8, html, "ProseMirror-widget") == null) return error.MissingWidgetHtml;

    // Decoration diff & spans & range index
    const diffR = diffDecorationSets(&view.decorations, &mappedSet);
    if (!diffR.changed) return error.ExpectedDecoDiff;
    let spans = try buildDecoratedSpans(alloc, &view.decorations, 11);
    defer {
        for (*sp of spans.items) sp.deinit(alloc);
        spans.deinit(alloc);
    }
    if (spans.items.len < 2) return error.ExpectedSplitSpans;
    let rIdx = try DecorationRangeIndex.build(alloc, &view.decorations);
    defer rIdx.deinit();
    if (rIdx.countByKind(.widget) != 1 || rIdx.countByKind(.inline_deco) != 1) return error.BadRangeIndexCounts;

    // 5. Clipboard copy, cut, paste & HTML cleaning
    let evCopy = DOMEvent{ kind: .copy, timeStamp: 100 };
    if (!(try view.handleEvent(&evCopy))) return error.CopyFailed;
    if (view.lastClipboard == null || !std.mem.eql(u8, view.lastClipboard.?.text, "hello")) return error.BadCopiedText;

    let evPaste = DOMEvent.pasteEvent("", "<p data-pm-slice=\"0 0 []\">HI &amp; BYE</p>", 200);
    if (!(try view.handleEvent(&evPaste))) return error.PasteFailed;
    if (!std.mem.eql(u8, view.docText(), "HI & BYE world")) return error.BadPastedDoc;

    const cleaned = try cleanClipboardHtml(alloc, "<!--StartFragment--><meta charset=\"utf-8\"><span class=\"Apple-converted-space\">\xc2\xa0</span>ok<!--EndFragment-->");
    defer alloc.free(cleaned);
    if (!std.mem.eql(u8, cleaned, " ok")) return error.BadCleanedHtml;

    const wrapped = try wrapClipboardFragment(alloc, "<td>cell</td>");
    defer alloc.free(wrapped);
    if (!std.mem.startsWith(u8, wrapped, "<table>")) return error.BadWrappedTable;

    // 6. Keydown capture (ArrowLeft, Backspace) & beforeinput
    let evLeft = DOMEvent.keyDown("ArrowLeft", 37, 300);
    if (!(try view.handleEvent(&evLeft))) return error.ArrowLeftFailed;
    if (view.state.selection.head != 7) return error.BadHeadAfterLeft;

    let evBs = DOMEvent.keyDown("Backspace", 8, 310);
    if (!(try view.handleEvent(&evBs))) return error.BackspaceFailed;
    if (!std.mem.eql(u8, view.docText(), "HI & BE world")) return error.BadTextAfterBs;

    const biType = parseBeforeInputType("insertText");
    const biRes = try handleBeforeInputAction(&view.state, biType, "Y", BrowserInfo.defaultHost(), 320);
    if (!biRes.handled || biRes.tr == null) return error.BeforeInputFailed;
    let biTr = biRes.tr.?;
    try view.dispatch(&biTr);
    if (!std.mem.eql(u8, view.docText(), "HI & BYE world")) return error.BadTextAfterBeforeInput;

    // 7. Composition / IME controller
    let comp = CompositionController.init(alloc);
    defer comp.deinit();
    try comp.begin(&view.dom, &view.viewTree, view.dom.rootId, 0, 400);
    if (!comp.isComposing()) return error.ExpectedComposing;
    try comp.update("nihao");
    const committed = try comp.finish("你好", 450);
    defer alloc.free(committed);
    if (!std.mem.eql(u8, committed, "你好") || comp.isComposing()) return error.BadComposeFinish;

    // 8. Multi-line layout & nested scroll container chain
    let layout = MultiLineLayout.init(alloc, 8.0, 20.0, 80.0);
    defer layout.deinit();
    try layout.layoutText("first line\nsecond line", 0.0, 0.0);
    if (layout.lineCount() < 2) return error.ExpectedMultiLine;
    const downPos = layout.verticalMotionPos(2, 1, null);
    if (downPos == null || downPos.? <= 10) return error.BadVerticalMotion;

    let containers: [1]ScrollContainer = [ScrollContainer{
        domId: 0,
        viewportRect: DomRect.init(0.0, 0.0, 400.0, 100.0),
        scrollTop: 0.0,
        scrollLeft: 0.0,
        scrollWidth: 400.0,
        scrollHeight: 500.0,
    }];
    const sDelta = scrollChainIntoView(&containers, Coords{ left: 10.0, right: 10.0, top: 150.0, bottom: 170.0 }, ScrollMargin.uniform(5.0), ScrollMargin.uniform(5.0));
    if (!sDelta.scrolled || containers[0].scrollTop <= 0.0) return error.ExpectedScroll;

    // 9. NodeViewRegistry, PluginViewManager, DragDrop, DiffScript, Schema bridge
    let nvReg = NodeViewRegistry.init(alloc);
    defer nvReg.deinit();
    try nvReg.registerSpec(NodeViewSpec{ nodeType: "code_block", tagName: "pre" });
    const nvId = (try nvReg.createInstance(&view.dom, "code_block")).?;
    if (nvReg.activeCount() != 1) return error.BadNodeViewCount;
    try nvReg.getInstanceMut(nvId).?.onSelect(&view.dom);
    if (!nvReg.getInstanceMut(nvId).?.selected) return error.ExpectedNodeViewSelected;

    let pvm = PluginViewManager.init(alloc);
    defer pvm.deinit();
    try pvm.addProps(PluginViewProps{ id: "p1", classAttr: "extra-cls", styleAttr: "font-size:14px" });
    let mergedAttrs = try pvm.mergeAttributes(alloc, "ProseMirror");
    defer mergedAttrs.deinit(alloc);
    if (!std.mem.eql(u8, mergedAttrs.classValue, "ProseMirror extra-cls")) return error.BadMergedClass;

    let ddc = DragDropController{};
    ddc.beginDrag(0, 4, false);
    if (ddc.computeAdjustedInsertPos(10) != 6) return error.BadDragAdjust;

    const script = computeDiffScript("abcde", "abXYde");
    if (script.identical || script.count != 3) return error.BadDiffScript;

    const plan = planSelectionRestore(&view.dom, &view.viewTree, &view.state, macSafari, false);
    * = plan;

    let schema = try createViewBasicSchema(alloc);
    defer schema.deinit(alloc);
    const sInfo = inspectSchemaForView(&schema);
    if (!sInfo.hasParagraph || !sInfo.hasStrongMark) return error.BadSchemaInspect;
    if (!std.mem.eql(u8, defaultDomTagForNode(&schema, "paragraph"), "p")) return error.BadDefaultTag;

    // 10. DOMObserver mutation flush
    try view.registerMutation(MutationRecord{ kind: .characterData, targetId: view.dom.rootId });
    * = try view.flushDOMMutations(500);
    if (view.observer.flushCount != 1) return error.BadObserverFlush;
}
