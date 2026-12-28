// Origin: Ported from _ref/blood/pkg/ui/window/ (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified barrel exports for `@cap/ui/window`: host capabilities registry (`caps`), 64-byte
// display metrics, `LiveBox` & `Surface` resolution (`display`), frame allocation budget &
// pre-reserved slabs (`reserve`), `WindowCore` & `WindowInputMachine` (`core`, `coreEvents`),
// cross-platform `WindowShell` + `FakeHost`/`VTableHost` (`shell`), and `WindowRunner` (`run`).

export {
    CapState, HostCap, CapAudit, WindowCaps,
    CAP_EXTERNAL_PUMP, CAP_REDUCE_MOTION, CAP_FILE_DROP,
    CAP_ACTIVE_MASK, CAP_RESERVED_MASK, CAP_ALL_REGISTERED,
    CAP_COUNT, CAP_ACTIVE_COUNT, CAP_NEXT_FREE_BIT, ALL_HOST_CAPS,
    CAP_TRIS, CAP_ICONS, CAP_GLASS, CAP_HAPTICS, CAP_HOTKEYS, CAP_EXTERNAL_TEX,
    CAP_SHADER_RELOAD, CAP_UI_SCALE, CAP_PANEL_ORIGIN, CAP_LAYER_OVERLAY,
    CAP_SCREEN_SHARE_PRIV, CAP_DOCK_ICON, CAP_HIDE_TO_APP, CAP_A11Y, CAP_IME,
    CAP_QUAD_FROST, CAP_MAC_ALL, Capabilities,
    capBitMask, capFindCollision, capMasksDisjoint, allHostCapMasks,
    capsHasCap, capsWithCap, capsWithoutCap, capsUnion, capsIntersect,
    capsUnknownBits, capsReservedBits, capsActiveOnly, capsCount,
} from "./caps.cp";

export {
    DISPLAY_HAS_NOTCH, DISPLAY_IS_PRIMARY, DISPLAY_TOP_LEFT_ORIGIN,
    WindowDisplayMetrics, LiveViewportSlot, LiveBoxTracker, SurfaceRegistry,
    LiveBox, LiveAt, LiveTarget, SurfaceAt, SurfacePlacement, TriAt,
    SURFACE_DELTA_EPS, surfacesDiffer, collectSurfaces,
    SurfaceMode, StandardSurfaceSpec, FloatingPanelSpec, OverlayHudSpec, HeadlessSurfaceSpec,
    PanelFocus, BackingScale, WindowLevel, PointerCursor,
    liveGroup, liveBindingsOkSlab, recordLiveFromShown, stableSortTrisByNode, resolveTris,
} from "./display.cp";

export {
    STROKE_FLOOR, CANVAS_FLOOR, TRI_FLOOR, PAINT_FLOOR, TAG_FLOOR, CLIP_FLOOR, SURFACE_FLOOR,
    FADE_TEXT_FLOOR, FADE_ICON_FLOOR, FADE_BYTE_FLOOR, SCROLL_RESERVE, PREEDIT_RESERVE,
    OPTED_NODE_LANE_COUNT, WindowSidecarCaps, FrameBudget, FadeNeed, DraftTrim,
    AccessReserveSlab, RoutingReserveSlab,
    growVec, growBytes, reserveFloor, frameKeysCap, routingBackdropsCap, nextPow2From,
    reserveDecl, reserveLaid, reserveSizes, reserveShown, declClipBound, declFadeNeed,
    ensureSidecars, reserveScrollEphemera, reserveIdIndex, reserveTrackSlots, reserveTracks,
    ensureTrackCapacity, trimTarget, shrinkCopyVec, shrinkCopyBytes, resetVec, resetBytes,
    trimTracks, trimSidecars,
} from "./reserve.cp";

export {
    EV_TICK, EV_RESIZE, EV_MOVE, EV_DOWN, EV_UP, EV_SCROLL, EV_KEY, EV_TEXT, EV_MENU, EV_QUIT,
    EV_HOTKEY, EV_BLUR, EV_FOCUS, EV_MODS, EV_PREEDIT, EV_COMMIT, EV_A11Y_ACTION, EV_KEY_UP,
    COMMIT_COMPOSED, MOD_REPEAT,
    WHEEL_PHASE_NONE, WHEEL_PHASE_MAY_BEGIN, WHEEL_PHASE_BEGAN, WHEEL_PHASE_CHANGED,
    WHEEL_PHASE_STATIONARY, WHEEL_PHASE_ENDED, WHEEL_PHASE_CANCELLED,
    WHEEL_PHASE_SHIFT, WHEEL_MOMENTUM_SHIFT, WHEEL_PHASE_MASK, WHEEL_MOMENTUM_MASK, WHEEL_PRECISE,
    HOST_BUTTON_SHIFT, HOST_BUTTON_MASK, A11Y_ACT_PRESS, A11Y_ACT_FOCUS, A11Y_ACT_VOICE,
    HOST_KEY_TAB, HOST_KEY_ENTER, HOST_KEY_ESCAPE, HOST_KEY_SPACE, HOST_KEY_BACKSPACE,
    HOST_KEY_UP, HOST_KEY_DOWN, HOST_KEY_LEFT, HOST_KEY_RIGHT,
    HOST_KEY_F1, HOST_KEY_F2, HOST_KEY_F3, HOST_KEY_F4, HOST_KEY_F5, HOST_KEY_F6,
    HOST_KEY_F7, HOST_KEY_F8, HOST_KEY_F9, HOST_KEY_F10, HOST_KEY_F11, HOST_KEY_F12,
    HOST_KEY_INSERT, HOST_KEY_DELETE, HOST_KEY_HOME, HOST_KEY_END, HOST_KEY_PAGE_UP, HOST_KEY_PAGE_DOWN,
    ScrollPhase, InputMeta, DecodedInputKind, DecodedInput, HostClipMode, RouteStage, RouteDriver,
    RT_ALIVE, RT_FROZE_POINTER, DEFAULT_DOUBLE_CLICK_NS, DEFAULT_DOUBLE_CLICK_RADIUS,
    DEFAULT_DRAG_THRESHOLD, MAX_CLICK_COUNT, RegisteredHotkey, WindowInputTransition, WindowInputMachine,
    buttonFromMods, packButtonMods, a11yEventId, packA11yEvent, macKey, macMods, macModBits,
    wheelPhaseFromRaw, wheelPhaseRaw, wheelPhase, wheelMomentumPhase, wheelPrecise, packWheelMods,
    evNeedsRoutes, inputMetaFromHost, decodeHostEvent, decodeImeEvent,
} from "./coreEvents.cp";

export {
    CLOSE_WRONG_THREAD, IMAGE_INVALID_RELEASED, MAX_TRACKED_IMAGE_SLOTS,
    PendingSubmit, PresentArgs, ResolvedSubmit, WindowInfo, RunMotion, RunAnchor, WindowCore,
    shellFlag, shellBytes, runAnchor,
} from "./core.cp";

export {
    PanelPoint, WindowHostVTable, VTableHost, FakeHostSlot, FakeHost, FdWake,
    LiveRelayoutSlot, LiveRelayoutPool, WindowShell,
    clampMinPt, clampOpenDim, liveRelayoutActive, overlayRectValid, overlayRectCovered,
} from "./shell.cp";

export {
    NS_PER_MS, WakeupKind, WakeupEntry, WakeupEvent, WakeupScheduler,
    RunStage, RunStats, RunnerDrawOutcome, WindowRunner,
    presentWithAnim, presentWindow, presentWindowOffscreen, runSimple,
} from "./run.cp";
