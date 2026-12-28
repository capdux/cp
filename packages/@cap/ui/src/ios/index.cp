// Origin: Ported from _ref/blood/pkg/ui/ios/surface.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified barrel exports for `@cap/ui/ios`: iOS UIKit + Metal surface driver, safe-area &
// keyboard insets, UTF-16 selection & `UITextField` mirroring, VoiceOver A11y projection,
// touch-focus deferral routing, and suspend/resume snapshot codec. Pure Safe CP Strict-RAII.

export {
    REQ_WANTS_FRAME, REQ_WANTS_KEYBOARD, REQ_SNAPSHOT, REQ_DRAGGING,
    EV_SELECT, IOS_MAX_EDITOR_BYTES, IOS_DRAG_THRESHOLD_PT,
    IOS_SNAPSHOT_VERSION, IOS_MAX_SNAPSHOT_SCROLLS,
    IosInsets,
    byteAtUtf16, utf16AtByte,
    IosTextFieldMirror,
    IosScrollSnapshot, IosSnapshotState, decodeIosSnapshot,
    IosEditorRef, findCurrentField, activeEditor, activeFieldSelection,
    selectUtf16, cancel,
    IosRouteOutcome, route,
    visible, pushEditor,
    IosSurface,
} from "./surface.cp";

export {
    EV_TICK, EV_RESIZE, EV_MOVE, EV_DOWN, EV_UP, EV_SCROLL, EV_KEY,
    EV_BLUR, EV_PREEDIT, EV_COMMIT, EV_A11Y_ACTION,
    A11Y_ACT_PRESS, A11Y_ACT_FOCUS, A11Y_ACT_VOICE,
    HOST_KEY_ENTER, HOST_KEY_ESCAPE, HOST_KEY_TAB,
} from "../window/coreEvents.cp";
