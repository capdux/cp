// Origin: Ported from _ref/blood/pkg/ui/app/package.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified barrel exports for `@cap/ui/app`: declarative window & app specifications (`spec`),
// portable `Session`, `Wakeup`, `FrameRate`, `Cmds`/`Effect`, and BUI1 `Handoff` codec +
// `CrossWindowHandoff` (`session`), per-turn `Shell` sinks (`sinks`), multi-window `AppRunner`
// (`runner`), and pull-yield turn state machine (`runnerLoop`).

export {
    QUIT_APP, FD_WAKE_EVENT_KIND, CHANNEL_WAKE_EVENT_KIND,
    DEFAULT_IDLE_WAIT_MS, ACTIVE_WAIT_MS, DEGRADED_FD_WAIT_MS,
    PER_WINDOW_EVENT_CAP, MAX_LOGICAL_PT,
    Main, MAIN, AppPoint, Toolbar, ClosePolicy, QuitPolicy,
    StandardWindowKind, FloatingPanelKind, OverlayHudKind, WindowKind,
    themeEq, WindowSpec, FontSpecEntry, FontSet, OpenError, AppSpec,
    kindInitialSize, kindVisible, kindClosePolicy, kindMinSize, kindSidebarW,
    kindOrigin, kindLevel, clampMinPtApp, clampOpenDimApp, clampLogicalPt,
} from "./spec.cp";

export {
    StyleKey, StyleTarget, MorphSnapshot, sampleFinite, resumeMorphSnapshot,
    Wakeup, FrameRate, EffectKind, Effect, Cmds, LaterTimer, SceneState, Session,
    HANDOFF_MAGIC, HANDOFF_MAGIC_LEN, HANDOFF_VERSION_AT, HANDOFF_PAYLOAD_LEN_AT,
    HANDOFF_HEADER_LEN, HANDOFF_FIELD_KIND_AT, HANDOFF_FIELD_LEN_AT,
    HANDOFF_FIELD_PREFIX_LEN, HANDOFF_MAX_FIELD_LEN,
    HANDOFF_KIND_U64, HANDOFF_KIND_F32, HANDOFF_KIND_BOOL,
    HANDOFF_KIND_TEXT, HANDOFF_KIND_BYTES,
    HandoffError, HandoffBuf, HandoffWriter, HandoffReader,
    HandoffTicket, CrossWindowHandoff,
} from "./session.cp";

export {
    WinDecl, EveryDecl, AtDecl, FdDecl, ChannelWakeDecl, HotkeyDecl,
    ShellProbeTag, Shell, winIdEql,
} from "./sinks.cp";

export {
    HostVisibility, WindowSlot, LiveFd, LiveHotkey, CarriedWake, CarriedChange,
    WindowlessLater, LiveEvery, LiveAt, ShellCommitTag, ShellCommit,
    PendingShellTag, PendingShell, StepPhase, AppQuitState, QuitSource,
    TurnPumpTag, TurnPump, ChannelWakeEvent, ChannelWakeQueue, AppRunnerStats,
    backingScaleF32, slotEffectiveNowNs, AppRunner,
} from "./runner.cp";

export { RunnerLoop } from "./runnerLoop.cp";
