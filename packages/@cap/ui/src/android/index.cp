// Origin: Ported from _ref/blood/pkg/ui/android/package.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified barrel exports for `@cap/ui/android`: Android `CapView`/`ANativeActivity` wire events,
// TalkBack projection, native soft-keyboard/IME overlay, and retained `AndroidSurface<Msg>`.

export {
    REQ_WANTS_FRAME, REQ_WANTS_KEYBOARD, REQ_SNAPSHOT, REQ_HANDLED, REQ_DRAGGING,
    REQ_BACK, REQ_CAPTURE, REQ_STOP_FLING, REQ_BACK_PREVIEW, EDITOR_BYTES_SHIFT, MAX_EDITOR_BYTES,
    EV_EDGES, EV_PINCH, EV_EDIT, EV_SUBMIT, EV_EDITOR_HEIGHT, EV_ACCESS, EV_ACCESS_ACTION,
    EV_EXTERNAL, EV_TEXT_SCALE, EV_BACK, EV_IME, EV_EDITOR_READY, EV_EDITOR_DISMISS,
    EV_EDITOR_TAP, EV_DISPLAY_RATE, BACK_START, BACK_PROGRESS, BACK_COMMIT, BACK_CANCEL,
    MOD_NON_FINGER, SCROLL_VELOCITY_BYTES, EDGES_WIRE_BYTES, TEXT_SCALE_CURVE_BYTES,
    AndroidInsets, Edges, ScrollVelocity, BackPreview, ImeSample, PinchSample,
    scrollVelocity, encodeScrollVelocity, decodeBackPreview, encodeBackPreview,
    decodeImeSample, decodePinch, scaledSize, encodeLinearTextScaleCurve, stripNonFinger,
} from "./view.cp";

export {
    LONG_CLICK, SCROLL_FORWARD, SCROLL_BACKWARD, SET_TEXT, CUSTOM, SET_PROGRESS,
    EXPAND, COLLAPSE, DISMISS, TAG_CLICK_LABEL, TAG_RANGE, TAG_TRAVERSAL, TAG_FOCUS_REQ,
    TAG_PANE_TITLE, TAG_LOCALE, TAG_EXPAND, TAG_COLLAPSE, TAG_DISMISS, FLAG_LIVE_POLITE,
    ReaderActionKind, ReaderAction, AccessActionEvent,
    decodeAccessAction, scrollPageScene, readerEnabledScene, visibleScene, projectReaderScene,
} from "./access.cp";

export {
    EDITOR_TAP_LAST_VISIBLE_LINE, EDITOR_TAP_BYTES, IME_FOLLOW_SCALE, EDITOR_SPAN_MEDIUM,
    EDITOR_WIRE_HEADER_BYTES, EDITOR_WIRE_SPAN_BYTES,
    EDITOR_ACTION_DOCK_TO_IME, EDITOR_ACTION_HOLD_IME, EDITOR_ACTION_NO_CAP_SENTENCES,
    EDITOR_ACTION_SHOW_IME_WHILE_HELD, EDITOR_ACTION_FORWARD_ARROWS, EDITOR_ACTION_TOP_INSET,
    EDITOR_ACTION_SWIPE_DISMISS, EDITOR_ACTION_FOLLOW_CARET, EDITOR_ACTION_SMOOTH_IME_STEP,
    EDITOR_ACTION_HIDE_PAINT, EDITOR_ACTION_IME_FOLLOW, EDITOR_ACTION_BG_RGB,
    EditorTap, Keyboard, ReturnKey, ImeFollow, EditorSpan, Utf16Selection,
    EditResultKind, EditResult, SubmitEvent, AndroidEditor,
    utf8BoundaryFloor, utf16ToUtf8Offset, utf8ToUtf16Offset,
    selectionToUtf16, selectionFromUtf16, decodeSubmitEvent,
    presentedField, noteEditorReadyScene, overlayScene, encodeEditPayload,
} from "./editor.cp";

export {
    MAX_TEXT_RUN_PX, MAX_TEXT_RUNS, MIN_DISPLAY_SCALE, FALLBACK_DISPLAY_SCALE,
    FOCUS_FADE_IN_MS, FOCUS_FADE_OUT_MS, MAX_FRAME_RATE_MILLI_HZ,
    ANDROID_SNAPSHOT_MAGIC, ANDROID_SNAPSHOT_VERSION,
    AndroidFrameRate, EncodedFrameRate, FontAssetBind, AndroidViewHostState,
    AndroidHandleTable, FocusFade, RestoredSurfaceMeta, AndroidSurface,
    maxTextRunDpForScale, encodeFrameRate, bindFontAsset, cancelScene,
} from "./android.cp";
