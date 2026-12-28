// Origin: Ported from _ref/blood/pkg/ui/doc/package.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified barrel exports for `@cap/ui/editor`: multiline `Document`, O(log N) `LineIndex`,
// UAX #29 boundary snapping, delta offset/span remapping, coalescing `DocHistory`,
// `EditorSession`, multi-pane `SharedDocument`, `EditorViewport`, and `HighlightTrack`.

export {
    DOC_COALESCE_WINDOW_NS, DOC_HISTORY_RESERVE_CAP,
    DocSelection, DocByteSpan, DocEdge,
    DocEditKind, EditCoalesceKind, DocEdit, DocEditDelta, HistoryLimit,
    LineCol, LineSpan,
    countNewlines, snapBoundaryDoc, boundary,
    mapOffsetBiased, mapOffsetTracked, mapOffset, remapSelection, remapSpan,
    LineIndex, DocChange, DocHistory, Document, reconcile, EditorSession,
} from "./doc.cp";

export {
    DOC_ACTION_DOCUMENT, DOC_ACTION_PANE, MAX_SHARED_PANES,
    HighlightKind, HighlightSpan, SyntaxHighlightFn, HighlightTrack,
    VisibleLines, EditorViewport, EditorIndentConfig, CaretMoveDir,
    EditorPreedit, SelectedLineRange, FindMatch, PaneSession,
    prevWordOffset, nextWordOffset, SharedDocument,
} from "./editor.cp";
