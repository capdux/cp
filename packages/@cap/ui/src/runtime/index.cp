// Origin: Ported from _ref/blood/pkg/ui/{step.blood,step_host.blood,menu.blood,memo.blood,rev.blood,choice.blood,live_box.blood,overscroll.blood,reserve.blood,app.blood,ui.blood} (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified public facade for `@cap/ui/runtime`: 4-phase Step Frame Engine (`Scene<Msg>`,
// `stepFrame`, `stepFrameWithView`, `stepHostFrame`, `stepHostDeferred`, `stepOutlineFrame`,
// `RuntimeSession<Msg>`), Context Menu / Submenu / Keyboard Navigation & Wire Codec (`Menu<Msg>`,
// `ContextMenuState`, `decodeMenu`), Revision Tracking (`Rev<T>`, `StampBuilder`), Checked Memo
// Coordination (`MemoGroup`, `beginMemo`/`endMemo`), Choice Helpers (`ChoiceSet`), Command Sink
// (`Effect<Msg>`, `Cmds<Msg>`), LiveBox Overrides, and Geometry/Id Facades. Pure Safe CP Strict-RAII.

import std from "std";
import { RaiiColError } from "cap:col";
import { Id, NO_KEY, ROOT_KEY, Rect, ThemeKind, key } from "../gpu/abi.cp";
import * as core from "./stepCore.cp";
import * as post from "./stepPost.cp";

export {
    // Geometry & identity helpers (ui.blood)
    Axis, RectPair, SpanSplit, splitSpan, rectContainsF64, rectOffset, rectInsetXY, rectInset,
    rectWithW, rectWithH, rectSplitLeft, rectSplitTop, rectIntersect, snappedEdge,
    splitmixMix, uiWyFold, uiHashBytesSlice, idChildBytes, idIndex, keyOf,
    // Revision tracking & dependency stamping (rev.blood)
    nextRevStamp, Rev, makeRev, stampMix, stampBytes,
    STAMP_UNIT, STAMP_STR, STAMP_BYTES, STAMP_NONE, STAMP_SOME,
    STAMP_TUP2, STAMP_TUP3, STAMP_TUP4, STAMP_COLOR, STAMP_SIZE, STAMP_RECT,
    STAMP_INSETS, STAMP_SIZING, STAMP_FONT, STAMP_THEME, STAMP_MEMO2, STAMP_MEMO3,
    UiTheme, stampBool, stampU8, stampU16, stampU32, stampU64, stampI32, stampI64,
    stampF32, stampF64, stampStr, stampSlice, stampId, stampOpt,
    stampTuple2, stampTuple3, stampTuple4, stampColor, stampSize, stampRect,
    stampInsets, stampSizing, stampAlign, stampJustify, stampTextAlign,
    stampMotionPref, stampTokenTheme, stampFont, stampUiTheme, StampBuilder,
    // Choice helpers (choice.blood)
    ChoiceEntry, ChoiceSet,
    // Effects & command sink (app.blood)
    AfterEffect, AnimateEffect, EffectKind, Effect, effectMap, Cmds, makeCmds,
    // Memo coordination (memo.blood)
    MemoGroup, MemoDrawState, memoInvalidate, memoEdit, memoStamp2, memoStamp3,
    beginMemo, beginMemoPrefixed, endMemo, abortMemo, takeMemoBook,
    // LiveBox paint overrides (live_box.blood)
    isLiveGroupKind, LiveBox, bindLiveBox, LiveBoxTable,
} from "./helpers.cp";

export {
    // Wire constants & bounds
    MENU_WIRE_VERSION, MENU_TAG_ITEM, MENU_TAG_LINE, MENU_TAG_SUBMENU_START, MENU_TAG_SUBMENU_END,
    MENU_FLAG_ENABLED, MENU_FLAG_CHECKED, MENU_FLAG_HAS_KEY,
    MAX_MENU_DEPTH, MAX_MENU_NODES, MAX_MENU_LABEL_BYTES, MAX_MENU_WIRE_BYTES,
    // Shortcut chords & sanitization
    KeyChord, modsToBits, isHiddenOrControl, menuIsValidCharScalar, menuIsValidKeyCode,
    menuNormalizeCharCode, cmd, cmdShift, alt, keys, menuSanitizeLabelInto,
    // Declarative Menu builder & strict wire codec
    MenuNodeKind, MenuNode, Menu, createMenu,
    MenuDecodeError, DecodedMenu, decodeMenu,
    // Interactive Context Menu / Submenu / Keyboard Navigation state machine
    NO_MENU_NODE, MenuOpenSpec, MenuPanelState, MenuNavKind, MenuNavOutcome,
    findSubmenuEnd, ContextMenuState,
} from "./menu.cp";

export {
    // Core Scene runtime, timers, display rate, fling & capacity management
    LATER_RESERVE, DEFAULT_DISPLAY_HZ,
    STEP_FLAG_HOVER_ONLY, STEP_FLAG_FULLSCREEN, STEP_FLAG_NEED_DRAW,
    Later, HostClip, FrameRate, cleanFrameRate,
    FlingKind, FlingState, StepCtx, RuntimeTelemetry,
    nextWindowCapacity, syncDeclToA11y, syncShownToA11y, syncViewDeclInto, Scene,
} from "./stepCore.cp";

export {
    // Phase 1 Build & Phase 2 Layout + Host measure retry
    MAX_MEASURE_RETRY_PASSES, declStyleSig, membersFingerprint,
    listShiftTarget, shiftList, targetLiveAdmitted, focusButton,
    clearPendingFocus, validatePendingFocus, alphaEntering, focusEntering, focusZeroAlphaNode,
    FocusTiming, applyFocusEffect, resolvePendingFocusKey, activateConfirmedFocus, resolvePendingFocus,
    prepareBuildView, finalizeBuildPhase, stepEndDraw, beginDraft, finishRefreshLive,
    stepAbortDraw, stepBegin, LayoutMode, LayoutOutcome, runLayoutPhase, runLayoutPhaseWithTaffy,
    HostStepContext,
} from "./stepLayout.cp";

export {
    // Phase 3 Paint, GPU Encode & PresentPlan / HeadlessStepBackend
    EncodeScratch, copyShownToEncodeShown, applyLiveBoxesToBuffers, encodeFrameToScratch,
    shownPropPose, canReuseShownPose, syncSceneHoverSidecars,
    PaintPhaseOutcome, PresentPlan, runPaintPhase, HeadlessStepBackend,
} from "./stepPaint.cp";

export {
    // Input, Effect, Shortcut, IME, Wheel/Pan/Overscroll/Fling dispatch
    RuntimeInputKind, RuntimeInput, RuntimeInputMeta, PumpKind, Pump, InputStepOutcome,
    paintIf, wheelEndsStretch, runEffect, dispatchPrepare, dispatchEnqueue, dispatchNextPump,
    popNextSend, popDueTimer, inputTickNeed, takePickMsg, tabFocus, isBehindModal,
    isFunctionKeyScalar, BoundKeyHit, boundOwnedKeySlot, boundScopeKeySlot, boundKeySlot,
    liveScrollTarget, scrollTargetLive, pickFlingOwner, findFlingCursor, flingCanAbsorb,
    isFlingCancelDown, consumeFlingCancelDown, finishFlingWheel, hasWheelDelta, finishHandledWheel,
    flingAllowsScroll, momentumAllowsInput, stepMomentum, onWheel, onPan, absorbFling,
    releaseStashedCancel, InputPhase, InputDriver, stepInputEvent,
} from "./stepInput.cp";

export {
    // Phase 4 Present, unified 4-phase stepFrame orchestrators & RuntimeSession
    StepOptions, finishPresentPhase, stepFrame, stepFrameWithView,
    stepHostFrame, stepHostDeferred, stepOutlineFrame,
    UpdatePumpSummary, pumpMessage, pumpDueTimers, InputPumpResult, pumpInput,
    PackedA11ySnapshot, RuntimeSession,
} from "./stepPost.cp";

// ============================================================================
// Top-Level `ui` Convenience Facades
// ============================================================================

/// Opens a new `Scene<Msg>` with capacity `cap` on viewport `(vw, vh)`.
pub fn openScene(comptime Msg: type, alloc: std.mem.Allocator, cap: usize, vw: f32, vh: f32): core.Scene<Msg> ! RaiiColError {
    return core.Scene<Msg>.open(alloc, cap, vw, vh);
}

/// Opens a complete `RuntimeSession<Msg>` ready for multi-frame `step` and `pumpInput`.
pub fn openSession(
    comptime Msg: type, alloc: std.mem.Allocator, cap: usize, vw: f32, vh: f32, theme: ThemeKind,
): post.RuntimeSession<Msg> ! RaiiColError {
    return post.RuntimeSession<Msg>.open(alloc, cap, vw, vh, theme);
}

/// Shorthand for a top-level stable UI key (`ROOT_KEY.child(name)`).
pub fn uiKey(name: []const u8): Id {
    return key(name);
}

/// Returns the root key basis (`ROOT_KEY`).
pub fn uiRootKey(): Id { return ROOT_KEY; }

/// Returns the absent key sentinel (`NO_KEY`).
pub fn uiNoKey(): Id { return NO_KEY; }

/// Convenience constructor for `Rect`.
pub fn uiRect(x: f32, y: f32, w: f32, h: f32): Rect { return Rect.init(x, y, w, h); }
