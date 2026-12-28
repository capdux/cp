// Origin: Ported from _ref/blood/pkg/ui/web/surface.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified public facade for `@cap/ui/web`: zero-import wasm32-ready `WebSurface<Msg>`,
// 128-byte `WebFrameHeader` (`@c struct`), 64-byte `SurfaceWire` portal placement (`@c struct`),
// growable 12-plane `WebFrameSnapshot`, wakeup scheduling, and UTF-16/UTF-8 DOM editor codecs.

export {
    // Wire ABI constants
    ABI_VERSION, HEADER_WORDS, HEADER_BYTES, PLANE_COUNT, DEFAULT_CAPACITY, MAX_EDIT_BYTES,
    FLAG_BUSY, FLAG_RING, FLAG_ANIMATING, FLAG_HAS_DEADLINE, FLAG_QUIT,
    FLAG_HAS_FOCUS_VALUE, FLAG_MODAL,
    SURFACE_VISIBLE, SURFACE_OVERLAY, CTRL_OVERLAY,
    EDIT_SELECT, EDIT_TYPE, EDIT_PASTE, EDIT_BACKSPACE, EDIT_FORWARD_DELETE,
    EDIT_CUT, EDIT_UNDO, EDIT_REDO, EDIT_COMMIT,
    WASM_EXPORT_ALLOC, WASM_EXPORT_FREE, WASM_EXPORT_OPEN,
    WASM_EXPORT_CLOSE, WASM_EXPORT_STEP, WASM_EXPORT_EDIT,
    // C-ABI structs & 12-plane snapshot
    SurfaceWire, WebFrameHeader, WebWakeupKind, WebWakeup, FrameHeader,
    WebPlaneId, WebPlaneSpan, WebFrameSnapshot,
    // Serialization, modal detection, run filtering & DOM editor helpers
    writeHeader, writeHeaderBytes, readHeaderBytes, quitHeader,
    decodeEditOp, encodeEditOp, utf8Valid, utf8ToUtf16Offset, utf16ToUtf8Offset,
    hasActiveModalDialog, SelectionPair, hasSortedNode, filterNonEditableRuns,
    // Browser WASM surface driver
    WebSurface,
} from "./surface.cp";
