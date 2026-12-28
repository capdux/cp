// Origin: Ported from _ref/blood/pkg/ui/window/core.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Shared cross-platform `HostEvent` wire codec (`EV_*`, `WHEEL_PHASE_*`, `HOST_KEY_*`, `A11Y_ACT_*`),
// sans-I/O `RouteDriver` event-routing state machine, and full `WindowInputMachine` (pointer hover,
// capture, multi-click count, drag gesture thresholds, focus/blur save-restore, IME composition &
// commit, horizontal/vertical/momentum scroll, modifier tracking, and system/local hotkeys).

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    HostEvent, Id, NO_KEY, NO_NODE, Rect, absF32, isFiniteF32, nonnegF32,
} from "../gpu/abi.cp";
import {
    EditKeyKind, KeyIn, KeyKind, Mods, editKey, editKeyOn,
} from "../text/editCore.cp";
import {
    Button, DragEvent, DragKind, Input, SceneInputKind,
} from "../view/events.cp";

// ============================================================================
// HostEvent Wire Constants (`ui_host_abi.h` / `window/core.blood`)
// ============================================================================

pub const EV_TICK: u32 = 1;
pub const EV_RESIZE: u32 = 2;
pub const EV_MOVE: u32 = 3;
pub const EV_DOWN: u32 = 4;
pub const EV_UP: u32 = 5;
/// Scroll delta in 1/16 pt using content-motion sign (`+a` content right, `+b` content down).
pub const EV_SCROLL: u32 = 6;
pub const EV_KEY: u32 = 7;
pub const EV_TEXT: u32 = 8;
pub const EV_MENU: u32 = 9;
pub const EV_QUIT: u32 = 10;
pub const EV_HOTKEY: u32 = 11;
pub const EV_BLUR: u32 = 12;
pub const EV_FOCUS: u32 = 13;
pub const EV_MODS: u32 = 14;
/// Active IME preedit updated: `mods` = UTF-8 byte length (`0` = cleared), `a..b` = cursor byte range.
pub const EV_PREEDIT: u32 = 15;
/// Committed text: `mods` = `COMMIT_COMPOSED` or `MOD_REPEAT`; `a` = UTF-8 byte length, `b` = first scalar.
pub const EV_COMMIT: u32 = 16;
/// Native accessibility action: `mods` = `A11Y_ACT_*`, `(a, b)` = low/high 32-bit halves of `Id`.
pub const EV_A11Y_ACTION: u32 = 17;
/// Key released: `mods` = modifier bits, `a` = named `HOST_KEY_*` or lowercase scalar, `b` = raw key code.
pub const EV_KEY_UP: u32 = 18;

/// `EV_COMMIT` `mods` bit set when active marked/preedit text preceded the commit.
pub const COMMIT_COMPOSED: u32 = 1;
/// Auto-repeat flag on `EV_KEY`, `EV_TEXT`, and uncomposed `EV_COMMIT` (`UI_MOD_REPEAT`).
pub const MOD_REPEAT: u32 = 16;

/// `EV_SCROLL` `mods` packing (bits 16..22; bits 0..3 remain modifier keys).
pub const WHEEL_PHASE_NONE: u32 = 0;
pub const WHEEL_PHASE_MAY_BEGIN: u32 = 1;
pub const WHEEL_PHASE_BEGAN: u32 = 2;
pub const WHEEL_PHASE_CHANGED: u32 = 3;
pub const WHEEL_PHASE_STATIONARY: u32 = 4;
pub const WHEEL_PHASE_ENDED: u32 = 5;
pub const WHEEL_PHASE_CANCELLED: u32 = 6;
pub const WHEEL_PHASE_SHIFT: u5 = 16;
pub const WHEEL_MOMENTUM_SHIFT: u5 = 19;
pub const WHEEL_PHASE_MASK: u32 = 0x0007_0000;
pub const WHEEL_MOMENTUM_MASK: u32 = 0x0038_0000;
pub const WHEEL_PRECISE: u32 = 0x0040_0000;

/// `EV_DOWN` / `EV_UP` `mods` packing (bits 16..17; `0` = Left, `1` = Right, `2` = Middle).
pub const HOST_BUTTON_SHIFT: u5 = 16;
pub const HOST_BUTTON_MASK: u32 = 0x0003_0000;

pub const A11Y_ACT_PRESS: u32 = 1;
pub const A11Y_ACT_FOCUS: u32 = 2;
pub const A11Y_ACT_VOICE: u32 = 3;

/// Shared wire key codes carried in `HostEvent.a` (`UI_KEY_*`).
pub const HOST_KEY_TAB: i32 = 9;
pub const HOST_KEY_ENTER: i32 = 13;
pub const HOST_KEY_ESCAPE: i32 = 27;
pub const HOST_KEY_SPACE: i32 = 32;
pub const HOST_KEY_BACKSPACE: i32 = 127;
pub const HOST_KEY_UP: i32 = 63232;
pub const HOST_KEY_DOWN: i32 = 63233;
pub const HOST_KEY_LEFT: i32 = 63234;
pub const HOST_KEY_RIGHT: i32 = 63235;
pub const HOST_KEY_F1: i32 = 63236;
pub const HOST_KEY_F2: i32 = 63237;
pub const HOST_KEY_F3: i32 = 63238;
pub const HOST_KEY_F4: i32 = 63239;
pub const HOST_KEY_F5: i32 = 63240;
pub const HOST_KEY_F6: i32 = 63241;
pub const HOST_KEY_F7: i32 = 63242;
pub const HOST_KEY_F8: i32 = 63243;
pub const HOST_KEY_F9: i32 = 63244;
pub const HOST_KEY_F10: i32 = 63245;
pub const HOST_KEY_F11: i32 = 63246;
pub const HOST_KEY_F12: i32 = 63247;
pub const HOST_KEY_INSERT: i32 = 63271;
pub const HOST_KEY_DELETE: i32 = 63272;
pub const HOST_KEY_HOME: i32 = 63273;
pub const HOST_KEY_END: i32 = 63275;
pub const HOST_KEY_PAGE_UP: i32 = 63276;
pub const HOST_KEY_PAGE_DOWN: i32 = 63277;

/// Trackpad / inertial wheel scroll gesture phase.
pub enum ScrollPhase: u8 {
    None = 0,
    MayBegin = 1,
    Began = 2,
    Changed = 3,
    Stationary = 4,
    Ended = 5,
    Cancelled = 6,

    fn isActive(): bool {
        switch (_) {
            .MayBegin, .Began, .Changed, .Stationary => return true,
            else => return false,
        }
    }

    fn isTerminal(): bool {
        return _ == ScrollPhase.Ended || _ == ScrollPhase.Cancelled;
    }
}

// ============================================================================
// Wire Decoders & Encoders (Zero-Allocation)
// ============================================================================

/// Decodes the pointer button from `EV_DOWN` / `EV_UP` `HostEvent.mods`.
pub fn buttonFromMods(bits: u32): Button {
    const raw = (bits & HOST_BUTTON_MASK) >> HOST_BUTTON_SHIFT;
    if (raw == 1) return Button.Right;
    if (raw == 2) return Button.Middle;
    return Button.Left;
}

/// Packs modifiers and pointer button into `EV_DOWN` / `EV_UP` `HostEvent.mods`.
pub fn packButtonMods(mods: Mods, btn: Button): u32 {
    const b_raw: u32 = switch (btn) {
        .Left => 0,
        .Right => 1,
        .Middle => 2,
    };
    return macModBits(mods) | (b_raw << HOST_BUTTON_SHIFT);
}

/// Reconstructs the 64-bit `Id` packed into `EV_A11Y_ACTION`'s `(a, b)` low/high 32-bit halves.
pub fn a11yEventId(ev: HostEvent): Id {
    const lo: u64 = (@as(u32, @bitCast(ev.a))) as u64;
    const hi: u64 = (@as(u32, @bitCast(ev.b))) as u64;
    return Id{ bits: lo | (hi << 32) };
}

/// Encodes an `EV_A11Y_ACTION` `HostEvent` packing `id` into `(a, b)`.
pub fn packA11yEvent(action_kind: u32, id: Id, t_ns: u64): HostEvent {
    const lo: u32 = (id.bits & 0xFFFF_FFFF) as u32;
    const hi: u32 = ((id.bits >> 32) & 0xFFFF_FFFF) as u32;
    return HostEvent{
        kind: EV_A11Y_ACTION,
        mods: action_kind,
        a: @bitCast(lo),
        b: @bitCast(hi),
        t_ns: t_ns,
    };
}

/// Decodes a shared cross-platform host wire key code into `KeyIn`.
pub fn macKey(code: i32): KeyIn {
    if (code >= HOST_KEY_F1 && code <= HOST_KEY_F12) {
        return KeyIn.fnKey((code - HOST_KEY_F1 + 1) as u8);
    }
    if (code == HOST_KEY_TAB) return KeyIn.named(KeyKind.Tab);
    if (code == HOST_KEY_ENTER) return KeyIn.named(KeyKind.Enter);
    if (code == HOST_KEY_ESCAPE) return KeyIn.named(KeyKind.Escape);
    if (code == HOST_KEY_BACKSPACE) return KeyIn.named(KeyKind.Backspace);
    if (code == HOST_KEY_SPACE) return KeyIn.named(KeyKind.Space);
    if (code == HOST_KEY_UP) return KeyIn.named(KeyKind.Up);
    if (code == HOST_KEY_DOWN) return KeyIn.named(KeyKind.Down);
    if (code == HOST_KEY_LEFT) return KeyIn.named(KeyKind.Left);
    if (code == HOST_KEY_RIGHT) return KeyIn.named(KeyKind.Right);
    if (code == HOST_KEY_INSERT) return KeyIn.named(KeyKind.Insert);
    if (code == HOST_KEY_DELETE) return KeyIn.named(KeyKind.Delete);
    if (code == HOST_KEY_HOME) return KeyIn.named(KeyKind.Home);
    if (code == HOST_KEY_END) return KeyIn.named(KeyKind.End);
    if (code == HOST_KEY_PAGE_UP) return KeyIn.named(KeyKind.PageUp);
    if (code == HOST_KEY_PAGE_DOWN) return KeyIn.named(KeyKind.PageDown);
    const ch: u32 = if (code > 0) (code as u32) else 0;
    return KeyIn.charKey(ch);
}

/// Decodes `HostEvent.mods`: bit 0 Cmd, 1 Shift, 2 Option, 3 Ctrl (upper bits ignored).
pub fn macMods(bits: u32): Mods {
    return Mods{
        cmd: (bits & 1) != 0,
        shift: (bits & 2) != 0,
        opt: (bits & 4) != 0,
        ctrl: (bits & 8) != 0,
    };
}

/// Inverse of `macMods`: encodes `Mods` into low 4 bits of `HostEvent.mods`.
pub fn macModBits(m: Mods): u32 {
    return (if (m.cmd) 1 as u32 else 0 as u32)
        | (if (m.shift) 2 as u32 else 0 as u32)
        | (if (m.opt) 4 as u32 else 0 as u32)
        | (if (m.ctrl) 8 as u32 else 0 as u32);
}

/// Decodes a 3-bit `WHEEL_PHASE_*` wire code; reserved/unknown codes map to `ScrollPhase.None`.
pub fn wheelPhaseFromRaw(raw: u32): ScrollPhase {
    if (raw == WHEEL_PHASE_MAY_BEGIN) return ScrollPhase.MayBegin;
    if (raw == WHEEL_PHASE_BEGAN) return ScrollPhase.Began;
    if (raw == WHEEL_PHASE_CHANGED) return ScrollPhase.Changed;
    if (raw == WHEEL_PHASE_STATIONARY) return ScrollPhase.Stationary;
    if (raw == WHEEL_PHASE_ENDED) return ScrollPhase.Ended;
    if (raw == WHEEL_PHASE_CANCELLED) return ScrollPhase.Cancelled;
    return ScrollPhase.None;
}

/// Encodes `ScrollPhase` into its 3-bit `WHEEL_PHASE_*` wire code (`0..=6`).
pub fn wheelPhaseRaw(phase: ScrollPhase): u32 {
    switch (phase) {
        .None => return WHEEL_PHASE_NONE,
        .MayBegin => return WHEEL_PHASE_MAY_BEGIN,
        .Began => return WHEEL_PHASE_BEGAN,
        .Changed => return WHEEL_PHASE_CHANGED,
        .Stationary => return WHEEL_PHASE_STATIONARY,
        .Ended => return WHEEL_PHASE_ENDED,
        .Cancelled => return WHEEL_PHASE_CANCELLED,
    }
}

/// Decodes the direct-touch scroll phase packed into `EV_SCROLL`'s `HostEvent.mods`.
pub fn wheelPhase(mods: u32): ScrollPhase {
    return wheelPhaseFromRaw((mods & WHEEL_PHASE_MASK) >> WHEEL_PHASE_SHIFT);
}

/// Decodes the momentum scroll phase packed into `EV_SCROLL`'s `HostEvent.mods`.
pub fn wheelMomentumPhase(mods: u32): ScrollPhase {
    return wheelPhaseFromRaw((mods & WHEEL_MOMENTUM_MASK) >> WHEEL_MOMENTUM_SHIFT);
}

/// Whether `EV_SCROLL`'s `HostEvent.mods` reports precise (point/trackpad) scrolling deltas.
pub fn wheelPrecise(mods: u32): bool {
    return (mods & WHEEL_PRECISE) != 0;
}

/// Packs modifier keys, direct-touch phase, momentum phase, and precision into `EV_SCROLL.mods`.
pub fn packWheelMods(
    mods: Mods,
    phase: ScrollPhase,
    momentum_phase: ScrollPhase,
    precise: bool,
): u32 {
    return macModBits(mods)
        | (wheelPhaseRaw(phase) << WHEEL_PHASE_SHIFT)
        | (wheelPhaseRaw(momentum_phase) << WHEEL_MOMENTUM_SHIFT)
        | (if (precise) WHEEL_PRECISE else 0);
}

/// Non-positional events step pending routes mid-batch; positional pointer events target the last
/// presented geometry instead of an unsubmitted layout.
pub fn evNeedsRoutes(ev: HostEvent): bool {
    return ev.kind == EV_KEY || ev.kind == EV_KEY_UP || ev.kind == EV_MODS
        || ev.kind == EV_TEXT || ev.kind == EV_HOTKEY || ev.kind == EV_PREEDIT
        || ev.kind == EV_COMMIT || ev.kind == EV_A11Y_ACTION;
}

/// Auxiliary metadata extracted from a `HostEvent` for input dispatch.
pub struct InputMeta {
    button: Button = Button.Left,
    mods: Mods = Mods{},
    time_ns: u64 = 0,
    text_scalar: u32 = 0,
    repeat: bool = false,
    from_text: bool = false,
}

/// Extracts `InputMeta` from `ev`, falling back to `now_ns` when `ev.t_ns == 0`.
pub fn inputMetaFromHost(ev: HostEvent, now_ns: u64): InputMeta {
    const time_ns: u64 = if (ev.t_ns != 0) ev.t_ns else now_ns;
    if (ev.kind == EV_DOWN || ev.kind == EV_UP) {
        return InputMeta{ button: buttonFromMods(ev.mods), mods: macMods(ev.mods), time_ns: time_ns };
    }
    if (ev.kind == EV_MOVE || ev.kind == EV_SCROLL) {
        return InputMeta{ mods: macMods(ev.mods), time_ns: time_ns };
    }
    if (ev.kind == EV_KEY) {
        return InputMeta{ mods: macMods(ev.mods), time_ns: time_ns, repeat: (ev.mods & MOD_REPEAT) != 0 };
    }
    if (ev.kind == EV_TEXT) {
        const scalar: u32 = if (ev.b > 0) (ev.b as u32) else 0;
        return InputMeta{
            mods: macMods(ev.mods),
            time_ns: time_ns,
            text_scalar: scalar,
            repeat: (ev.mods & MOD_REPEAT) != 0,
            from_text: true,
        };
    }
    return InputMeta{ time_ns: time_ns };
}

/// Decoded high-level input kind produced by `decodeHostEvent` / `decodeImeEvent`.
pub enum DecodedInputKind: u8 {
    Tick = 0,
    Resize = 1,
    Move = 2,
    Down = 3,
    Up = 4,
    Wheel = 5,
    Key = 6,
    KeyUp = 7,
    ModsChange = 8,
    Cancel = 9,
    FocusWindow = 10,
    Activate = 11,
    FocusTarget = 12,
    VoiceTarget = 13,
    Preedit = 14,
    Commit = 15,
    Quit = 16,
}

/// Decoded `HostEvent` carrying full viewport-sign wheel deltas, scroll phases, IME spans, and metadata.
pub struct DecodedInput {
    kind: DecodedInputKind = DecodedInputKind.Tick,
    x: f32 = 0.0,
    y: f32 = 0.0,
    dx: f32 = 0.0,
    dy: f32 = 0.0,
    phase: ScrollPhase = ScrollPhase.None,
    momentum_phase: ScrollPhase = ScrollPhase.None,
    precise: bool = false,
    button: Button = Button.Left,
    key: KeyIn = KeyIn{},
    mods: Mods = Mods{},
    repeat: bool = false,
    target: Id = NO_KEY,
    cursor_start: u32 = 0,
    cursor_end: u32 = 0,
    composed: bool = false,
    text: []const u8 = "",
    time_ns: u64 = 0,
    raw_code: i32 = 0,

    fn toSceneInput(now_ns: u64): Input {
        const ts: u64 = if (_.time_ns != 0) _.time_ns else now_ns;
        switch (_.kind) {
            .Tick => return Input.tick(ts),
            .Resize => return Input.resize(_.x, _.y, ts),
            .Move => return Input.moveTo(_.x, _.y, ts),
            .Down => return Input.down(_.x, _.y, _.button, _.mods, ts),
            .Up => return Input.up(_.x, _.y, _.button, _.mods, ts),
            .Wheel => return Input.wheel(_.x, _.y, _.dx, _.dy, _.precise, ts),
            .Key => return Input.keyPress(_.key, _.mods, _.repeat, ts),
            .KeyUp => return Input.keyUp(_.key, _.mods, ts),
            .ModsChange => return Input.modsChange(_.mods, ts),
            .Cancel => return Input.cancel(ts),
            .FocusWindow => return Input.focusWindow(ts),
            .Activate => return Input.activate(_.target, ts),
            .FocusTarget => return Input{ kind: SceneInputKind.Focus, target: _.target, time_ns: ts },
            .VoiceTarget => return Input.activate(_.target, ts),
            .Preedit => return Input.compose(_.text, _.cursor_end as usize, ts),
            .Commit => return Input.textCommit(_.text, ts),
            .Quit => return Input.quit(false, ts),
        }
    }
}

/// Decodes a `HostEvent` into `DecodedInput`. Negates `EV_SCROLL` content-motion sign into
/// viewport-offset sign (`+dx` right, `+dy` down), matching `HostEvent.input` in `core.blood`.
pub fn decodeHostEvent(ev: HostEvent, pointer_x: f32, pointer_y: f32): DecodedInput? {
    if (ev.kind == EV_TICK) return DecodedInput{ kind: DecodedInputKind.Tick, time_ns: ev.t_ns };
    if (ev.kind == EV_RESIZE) return DecodedInput{ kind: DecodedInputKind.Resize, x: (ev.a as f32) / 16.0, y: (ev.b as f32) / 16.0, time_ns: ev.t_ns };
    if (ev.kind == EV_MOVE) return DecodedInput{ kind: DecodedInputKind.Move, x: (ev.a as f32) / 16.0, y: (ev.b as f32) / 16.0, mods: macMods(ev.mods), time_ns: ev.t_ns };
    if (ev.kind == EV_DOWN) return DecodedInput{ kind: DecodedInputKind.Down, x: (ev.a as f32) / 16.0, y: (ev.b as f32) / 16.0, button: buttonFromMods(ev.mods), mods: macMods(ev.mods), time_ns: ev.t_ns };
    if (ev.kind == EV_UP) return DecodedInput{ kind: DecodedInputKind.Up, x: (ev.a as f32) / 16.0, y: (ev.b as f32) / 16.0, button: buttonFromMods(ev.mods), mods: macMods(ev.mods), time_ns: ev.t_ns };
    if (ev.kind == EV_SCROLL) {
        return DecodedInput{
            kind: DecodedInputKind.Wheel, x: pointer_x, y: pointer_y,
            dx: 0.0 - (ev.a as f32) / 16.0, dy: 0.0 - (ev.b as f32) / 16.0,
            phase: wheelPhase(ev.mods), momentum_phase: wheelMomentumPhase(ev.mods),
            precise: wheelPrecise(ev.mods), mods: macMods(ev.mods), time_ns: ev.t_ns,
        };
    }
    if (ev.kind == EV_KEY && ev.a > 0) return DecodedInput{ kind: DecodedInputKind.Key, key: macKey(ev.a), mods: macMods(ev.mods), repeat: (ev.mods & MOD_REPEAT) != 0, time_ns: ev.t_ns, raw_code: ev.b };
    if (ev.kind == EV_KEY_UP && ev.a > 0) return DecodedInput{ kind: DecodedInputKind.KeyUp, key: macKey(ev.a), mods: macMods(ev.mods), time_ns: ev.t_ns, raw_code: ev.b };
    if (ev.kind == EV_TEXT && ev.b > 0) return DecodedInput{ kind: DecodedInputKind.Key, key: macKey(ev.b), mods: macMods(ev.mods), repeat: (ev.mods & MOD_REPEAT) != 0, time_ns: ev.t_ns };
    if (ev.kind == EV_HOTKEY) {
        const hk_id: u32 = if (ev.a >= 0) (ev.a as u32) else 0;
        return DecodedInput{ kind: DecodedInputKind.Key, key: KeyIn.hotkey(hk_id), mods: macMods(ev.mods), time_ns: ev.t_ns };
    }
    if (ev.kind == EV_MODS) return DecodedInput{ kind: DecodedInputKind.ModsChange, mods: macMods(ev.mods), time_ns: ev.t_ns };
    if (ev.kind == EV_BLUR) return DecodedInput{ kind: DecodedInputKind.Cancel, time_ns: ev.t_ns };
    if (ev.kind == EV_FOCUS) return DecodedInput{ kind: DecodedInputKind.FocusWindow, time_ns: ev.t_ns };
    if (ev.kind == EV_QUIT) return DecodedInput{ kind: DecodedInputKind.Quit, time_ns: ev.t_ns };
    if (ev.kind == EV_A11Y_ACTION) {
        const id = a11yEventId(ev);
        if (ev.mods == A11Y_ACT_PRESS) return DecodedInput{ kind: DecodedInputKind.Activate, target: id, time_ns: ev.t_ns };
        if (ev.mods == A11Y_ACT_FOCUS) return DecodedInput{ kind: DecodedInputKind.FocusTarget, target: id, time_ns: ev.t_ns };
        if (ev.mods == A11Y_ACT_VOICE) return DecodedInput{ kind: DecodedInputKind.VoiceTarget, target: id, time_ns: ev.t_ns };
    }
    return null;
}

/// Maps an `EV_PREEDIT` or `EV_COMMIT` host event carrying its UTF-8 payload into `DecodedInput`.
pub fn decodeImeEvent(ev: HostEvent, text: []const u8): DecodedInput? {
    if (ev.kind == EV_PREEDIT) {
        if (ev.mods == 0 || text.len == 0) return DecodedInput{ kind: DecodedInputKind.Preedit, text: "", cursor_start: 0, cursor_end: 0, time_ns: ev.t_ns };
        const a: u32 = if (ev.a < 0) 0 else (ev.a as u32);
        const b: u32 = if (ev.b < 0) 0 else (ev.b as u32);
        return DecodedInput{ kind: DecodedInputKind.Preedit, text: text, cursor_start: a, cursor_end: b, time_ns: ev.t_ns };
    }
    if (ev.kind == EV_COMMIT) {
        return DecodedInput{ kind: DecodedInputKind.Commit, text: text, composed: (ev.mods & COMMIT_COMPOSED) != 0, repeat: (ev.mods & MOD_REPEAT) != 0, time_ns: ev.t_ns };
    }
    return null;
}

// ============================================================================
// Sans-I/O `RouteDriver` State Machine (`core.blood`)
// ============================================================================

pub enum HostClipMode: u8 { Local = 0, Deferred = 1 }

pub enum RouteStage: u8 {
    Done = 0,
    TickInput = 1,
    StepDraw = 2,
    DispatchInput = 3,
}

pub const RT_ALIVE: u8 = 1;
pub const RT_FROZE_POINTER: u8 = 2;

/// Zero-allocation sans-I/O state machine driving single-callsite event routing (`beginTick`,
/// `beginRoute`, `beginStep`, `afterStepDraw`, `abort`) with backward-tick dropping and
/// deferred host clipboard I/O gating (`Cmd+C/X/V`).
pub struct RouteDriver {
    stage: RouteStage = RouteStage.Done,
    ev: HostEvent = HostEvent{ kind: 0, mods: 0, a: 0, b: 0, t_ns: 0 },
    flags: u8 = 0,
    measure_passes: u8 = 0,
    host_clip: HostClipMode = HostClipMode.Local,
    pointer_frozen: bool = false,
    preserve_pointer: bool = false,
    pending_tick_ns: u64 = 0,
    routed_count: u64 = 0,

    static fn idle(): RouteDriver { return RouteDriver{}; }

    fn alive(): bool { return (_.flags & RT_ALIVE) != 0; }

    /// True before the active event has entered dispatch (so paired host IME FIFO is unpopped).
    fn beforeDispatch(): bool {
        return _.stage == RouteStage.TickInput || _.stage == RouteStage.StepDraw;
    }

    /// Starts tick rebase / pre-event tick phase. Drops `EV_QUIT` immediately (`alive() == false`).
    fn beginTick(*_, ev: HostEvent, now_ns: *u64, quit: bool): bool {
        if (quit || ev.kind == EV_QUIT) {
            _.stage = RouteStage.Done;
            _.flags = 0;
            return false;
        }
        _.ev = ev;
        if (ev.t_ns > now_ns.*) {
            if (now_ns.* == 0) now_ns.* = ev.t_ns;
            if (ev.kind != EV_TICK) {
                _.pending_tick_ns = ev.t_ns;
                _.stage = RouteStage.TickInput;
                _.flags = RT_ALIVE;
                return true;
            }
        }
        _.stage = RouteStage.Done;
        _.flags = RT_ALIVE;
        return false;
    }

    /// Advances into dispatch, dropping backward `EV_TICK`s and deferring host clipboard chords.
    fn beginDispatch(*_, ev: HostEvent, now_ns: u64, has_host: bool, decoded: DecodedInput?, quit: bool): bool {
        _.ev = ev;
        _.host_clip = HostClipMode.Local;
        if (ev.kind == EV_TICK && ev.t_ns < now_ns) {
            _.stage = RouteStage.Done;
            _.flags = if (!quit) RT_ALIVE else 0;
            return false;
        }
        if (has_host) {
            if (d := decoded) {
                if (d.kind == DecodedInputKind.Key) {
                    const ek = editKey(d.key, d.mods);
                    if (ek.kind == EditKeyKind.Copy || ek.kind == EditKeyKind.Cut || ek.kind == EditKeyKind.Paste) {
                        _.host_clip = HostClipMode.Deferred;
                    }
                }
            }
        }
        _.stage = RouteStage.DispatchInput;
        _.flags = if (!quit) RT_ALIVE else 0;
        _.routed_count += 1;
        return true;
    }

    /// Begins a mid-batch route-step draw before non-positional events when routes are pending.
    fn beginMidBatchStep(*_, ev: HostEvent, needs_routes_step: bool, auto_confirm: bool): bool {
        _.ev = ev;
        if (auto_confirm && needs_routes_step && evNeedsRoutes(ev)) {
            const was_frozen = _.pointer_frozen;
            _.pointer_frozen = true;
            _.preserve_pointer = true;
            _.stage = RouteStage.StepDraw;
            _.measure_passes = 0;
            if (!was_frozen) _.flags |= RT_FROZE_POINTER;
            return true;
        }
        return false;
    }

    /// Completes a mid-batch route-step draw and releases temporary pointer preservation.
    fn finishMidBatchStep(*_) {
        _.preserve_pointer = false;
        if ((_.flags & RT_FROZE_POINTER) != 0) {
            _.pointer_frozen = false;
            _.flags &= ~RT_FROZE_POINTER;
        }
        _.stage = RouteStage.Done;
    }

    /// Marks the current event dispatch complete.
    fn finishDispatch(*_, quit: bool) {
        _.stage = RouteStage.Done;
        _.host_clip = HostClipMode.Local;
        _.flags = if (!quit) RT_ALIVE else 0;
    }

    /// Unwinds any active routing stage cleanly on early exit / callback abort.
    fn abort(*_) {
        if (_.stage == RouteStage.StepDraw) {
            _.preserve_pointer = false;
            if ((_.flags & RT_FROZE_POINTER) != 0) {
                _.pointer_frozen = false;
            }
        }
        _.host_clip = HostClipMode.Local;
        _.stage = RouteStage.Done;
        _.flags = 0;
        _.measure_passes = 0;
        _.pending_tick_ns = 0;
    }
}

// ============================================================================
// `WindowInputMachine`: Complete Window Interaction State Machine
// ============================================================================

/// Default double-click / multi-click interval (500 ms in nanoseconds).
pub const DEFAULT_DOUBLE_CLICK_NS: u64 = 500_000_000;
/// Default max pointer travel between successive clicks in a multi-click sequence (5.0 pt).
pub const DEFAULT_DOUBLE_CLICK_RADIUS: f32 = 5.0;
/// Default pointer movement threshold before initiating a drag gesture (4.0 pt).
pub const DEFAULT_DRAG_THRESHOLD: f32 = 4.0;
/// Maximum click-count tracked (single = 1, double = 2, triple = 3, quad = 4).
pub const MAX_CLICK_COUNT: u8 = 4;

/// A hotkey registered on the window (global or local shortcut).
pub struct RegisteredHotkey {
    id: u32 = 0,
    key_code: u32 = 0,
    mods: Mods = Mods{},

    fn eql(other: RegisteredHotkey): bool {
        return _.id == other.id && _.key_code == other.key_code
            && _.mods.cmd == other.mods.cmd && _.mods.shift == other.mods.shift
            && _.mods.opt == other.mods.opt && _.mods.ctrl == other.mods.ctrl;
    }
}

/// Summary of state transitions produced by feeding one event into `WindowInputMachine`.
pub struct WindowInputTransition {
    hover_changed: bool = false,
    focus_changed: bool = false,
    capture_changed: bool = false,
    click_fired: bool = false,
    click_count: u8 = 0,
    click_target: Id = NO_KEY,
    click_button: Button = Button.Left,
    has_drag: bool = false,
    drag_event: DragEvent = DragEvent{},
    scroll_fired: bool = false,
    scroll_dx: f32 = 0.0,
    scroll_dy: f32 = 0.0,
    scroll_phase: ScrollPhase = ScrollPhase.None,
    scroll_momentum: ScrollPhase = ScrollPhase.None,
    scroll_precise: bool = false,
    ime_preedit_changed: bool = false,
    ime_committed: bool = false,
    ime_composed: bool = false,
    hotkey_fired: bool = false,
    hotkey_id: u32 = 0,
    resize_fired: bool = false,
    resize_w: f32 = 0.0,
    resize_h: f32 = 0.0,
    edit_action: EditKeyKind = EditKeyKind.Pass,
    quit_requested: bool = false,
    needs_paint: bool = false,
    needs_layout: bool = false,
}

/// Complete window input state machine managing hover, focus/blur, pointer capture, multi-click
/// detection (click / double-click / triple-click), drag gesture thresholds, IME composition &
/// commit state, horizontal & vertical scroll with momentum phases, modifiers, and hotkeys.
pub struct WindowInputMachine {
    now_ns: u64 = 0,
    pointer_x: f32 = 0.0,
    pointer_y: f32 = 0.0,
    pointer_inside: bool = false,
    hovered: Id = NO_KEY,
    hover_gen: u64 = 0,

    // Press, capture & multi-click state
    pressed: Id = NO_KEY,
    pressed_button: Button = Button.Left,
    captured: Id = NO_KEY,
    press_origin_x: f32 = 0.0,
    press_origin_y: f32 = 0.0,
    click_count: u8 = 0,
    last_click_ns: u64 = 0,
    last_click_x: f32 = 0.0,
    last_click_y: f32 = 0.0,
    last_click_target: Id = NO_KEY,
    last_click_button: Button = Button.Left,
    double_click_ns: u64 = DEFAULT_DOUBLE_CLICK_NS,
    double_click_radius: f32 = DEFAULT_DOUBLE_CLICK_RADIUS,

    // Drag gesture state
    drag_active: bool = false,
    drag_target: Id = NO_KEY,
    drag_button: Button = Button.Left,
    drag_origin_x: f32 = 0.0,
    drag_origin_y: f32 = 0.0,
    drag_last_x: f32 = 0.0,
    drag_last_y: f32 = 0.0,
    drag_threshold: f32 = DEFAULT_DRAG_THRESHOLD,

    // Focus & window activation state
    window_focused: bool = true,
    focused: Id = NO_KEY,
    focus_visible: bool = false,
    saved_focus_on_blur: Id = NO_KEY,

    // IME preedit & commit state
    ime_composing: bool = false,
    ime_preedit: OwnedBytes,
    ime_cursor_start: u32 = 0,
    ime_cursor_end: u32 = 0,
    ime_last_commit: OwnedBytes,
    ime_last_composed: bool = false,
    ime_commit_count: u64 = 0,

    // Scroll & momentum state (supports native horizontal dx & Shift+vertical horizontal scroll)
    scroll_phase: ScrollPhase = ScrollPhase.None,
    scroll_momentum: ScrollPhase = ScrollPhase.None,
    scroll_precise: bool = false,
    scroll_accum_x: f32 = 0.0,
    scroll_accum_y: f32 = 0.0,
    scroll_target: Id = NO_KEY,
    shift_scroll_horizontal: bool = true,

    // Modifiers & registered hotkeys
    mods: Mods = Mods{},
    hotkeys: ManagedVec<RegisteredHotkey>,
    last_hotkey_id: u32 = 0,
    hotkey_fires: u64 = 0,

    static fn init(alloc: std.mem.Allocator): WindowInputMachine {
        return WindowInputMachine{
            ime_preedit: OwnedBytes.init(alloc),
            ime_last_commit: OwnedBytes.init(alloc),
            hotkeys: ManagedVec<RegisteredHotkey>.init(alloc),
        };
    }

    fn setFocus(*_, target: Id, visible: bool): bool {
        const changed = !_.focused.eql(target) || _.focus_visible != visible;
        _.focused = target;
        _.focus_visible = visible;
        return changed;
    }

    fn clearFocus(*_): bool {
        return _.setFocus(NO_KEY, false);
    }

    fn setCapture(*_, target: Id): bool {
        const changed = !_.captured.eql(target);
        _.captured = target;
        return changed;
    }

    fn releaseCapture(*_): bool {
        return _.setCapture(NO_KEY);
    }

    fn registerHotkey(*_, id: u32, key_code: u32, mods: Mods): bool ! RaiiColError {
        let list = _.hotkeys.asMutSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i].id == id) {
                list[i].key_code = key_code;
                list[i].mods = mods;
                return true;
            }
        }
        _.hotkeys.push(RegisteredHotkey{ id: id, key_code: key_code, mods: mods })?;
        return true;
    }

    fn unregisterHotkey(*_, id: u32): bool {
        const list = _.hotkeys.asSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (list[i].id == id) {
                * = _.hotkeys.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    fn matchLocalHotkey(key: KeyIn, mods: Mods): u32? {
        if (key.kind == KeyKind.Hotkey) return key.code;
        const code: u32 = key.code;
        const list = _.hotkeys.asSlice();
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            const hk = list[i];
            if (hk.key_code == code
                && hk.mods.cmd == mods.cmd && hk.mods.shift == mods.shift
                && hk.mods.opt == mods.opt && hk.mods.ctrl == mods.ctrl)
            {
                return hk.id;
            }
        }
        return null;
    }

    fn imePreeditSlice(): []const u8 { return _.ime_preedit.asSlice(); }
    fn imeLastCommitSlice(): []const u8 { return _.ime_last_commit.asSlice(); }

    /// Cancels any active IME composition and resets preedit bytes.
    fn cancelIme(*_): bool {
        if (!_.ime_composing && _.ime_preedit.len == 0) return false;
        _.ime_composing = false;
        _.ime_preedit.clearRetainingCapacity();
        _.ime_cursor_start = 0;
        _.ime_cursor_end = 0;
        return true;
    }

    /// Feeds a `HostEvent` (with optional hit target `hit_target` for pointer/scroll events and
    /// optional UTF-8 `ime_text` for `EV_PREEDIT`/`EV_COMMIT`) through the complete state machine.
    fn processHostEvent(
        *_,
        ev: HostEvent,
        hit_target: Id,
        ime_text: []const u8,
        mac_platform: bool,
    ): WindowInputTransition ! RaiiColError {
        let tr = WindowInputTransition{};
        const ev_ns: u64 = if (ev.t_ns != 0) ev.t_ns else _.now_ns;
        if (ev_ns > _.now_ns) _.now_ns = ev_ns;

        if (ev.kind == EV_QUIT) {
            tr.quit_requested = true;
            return tr;
        }

        if (ev.kind == EV_PREEDIT || ev.kind == EV_COMMIT) {
            if (d := decodeImeEvent(ev, ime_text)) {
                _.applyImeDecoded(d, *tr)?;
            }
            return tr;
        }

        const decoded = decodeHostEvent(ev, _.pointer_x, _.pointer_y) ?? return tr;
        switch (decoded.kind) {
            .Tick => {},
            .Resize => {
                tr.resize_fired = true;
                tr.resize_w = nonnegF32(decoded.x);
                tr.resize_h = nonnegF32(decoded.y);
                tr.needs_layout = true;
            },
            .Move => {
                _.pointer_x = decoded.x;
                _.pointer_y = decoded.y;
                _.pointer_inside = true;
                _.mods = decoded.mods;
                const eff_hover = if (!_.captured.isNone()) _.captured else hit_target;
                if (!eff_hover.eql(_.hovered)) {
                    _.hovered = eff_hover;
                    _.hover_gen += 1;
                    tr.hover_changed = true;
                    tr.needs_paint = true;
                }
                if (!_.pressed.isNone()) {
                    const dx_origin = decoded.x - _.press_origin_x;
                    const dy_origin = decoded.y - _.press_origin_y;
                    if (!_.drag_active) {
                        const dist_sq = dx_origin * dx_origin + dy_origin * dy_origin;
                        const thresh_sq = _.drag_threshold * _.drag_threshold;
                        if (dist_sq >= thresh_sq) {
                            _.drag_active = true;
                            _.drag_target = _.pressed;
                            _.drag_button = _.pressed_button;
                            _.drag_origin_x = _.press_origin_x;
                            _.drag_origin_y = _.press_origin_y;
                            _.drag_last_x = decoded.x;
                            _.drag_last_y = decoded.y;
                            tr.has_drag = true;
                            tr.drag_event = DragEvent{
                                kind: DragKind.Start,
                                x: decoded.x,
                                y: decoded.y,
                                start_x: _.drag_origin_x,
                                start_y: _.drag_origin_y,
                                dx: dx_origin,
                                dy: dy_origin,
                                rect: Rect.zero(),
                            };
                            tr.needs_paint = true;
                        }
                    } else {
                        const step_dx = decoded.x - _.drag_last_x;
                        const step_dy = decoded.y - _.drag_last_y;
                        _.drag_last_x = decoded.x;
                        _.drag_last_y = decoded.y;
                        tr.has_drag = true;
                        tr.drag_event = DragEvent{
                            kind: DragKind.Move,
                            x: decoded.x,
                            y: decoded.y,
                            start_x: _.drag_origin_x,
                            start_y: _.drag_origin_y,
                            dx: step_dx,
                            dy: step_dy,
                            rect: Rect.zero(),
                        };
                        tr.needs_paint = true;
                    }
                }
            },
            .Down => {
                _.pointer_x = decoded.x;
                _.pointer_y = decoded.y;
                _.pointer_inside = true;
                _.mods = decoded.mods;
                if (!hit_target.eql(_.hovered)) {
                    _.hovered = hit_target;
                    _.hover_gen += 1;
                    tr.hover_changed = true;
                }
                // Multi-click detection (same target, same button, within timeout and radius)
                const same_target = !hit_target.isNone() && hit_target.eql(_.last_click_target) && decoded.button == _.last_click_button;
                const within_time = ev_ns >= _.last_click_ns && (ev_ns - _.last_click_ns) <= _.double_click_ns;
                const dcx = decoded.x - _.last_click_x;
                const dcy = decoded.y - _.last_click_y;
                const within_dist = (dcx * dcx + dcy * dcy) <= (_.double_click_radius * _.double_click_radius);
                if (same_target && within_time && within_dist && _.click_count > 0) {
                    _.click_count = if (_.click_count < MAX_CLICK_COUNT) (_.click_count + 1) else 1;
                } else {
                    _.click_count = 1;
                }
                _.last_click_ns = ev_ns;
                _.last_click_x = decoded.x;
                _.last_click_y = decoded.y;
                _.last_click_target = hit_target;
                _.last_click_button = decoded.button;

                _.pressed = hit_target;
                _.pressed_button = decoded.button;
                _.press_origin_x = decoded.x;
                _.press_origin_y = decoded.y;
                _.drag_active = false;
                _.drag_target = NO_KEY;

                if (!hit_target.isNone()) {
                    if (_.setCapture(hit_target)) tr.capture_changed = true;
                    if (_.setFocus(hit_target, false)) tr.focus_changed = true;
                } else {
                    if (_.releaseCapture()) tr.capture_changed = true;
                    if (_.clearFocus()) tr.focus_changed = true;
                }
                tr.click_count = _.click_count;
                tr.needs_paint = true;
            },
            .Up => {
                _.pointer_x = decoded.x;
                _.pointer_y = decoded.y;
                _.mods = decoded.mods;
                const was_pressed = _.pressed;
                const was_btn = _.pressed_button;
                if (_.drag_active && decoded.button == _.drag_button) {
                    tr.has_drag = true;
                    tr.drag_event = DragEvent{
                        kind: DragKind.End,
                        x: decoded.x,
                        y: decoded.y,
                        start_x: _.drag_origin_x,
                        start_y: _.drag_origin_y,
                        dx: decoded.x - _.drag_last_x,
                        dy: decoded.y - _.drag_last_y,
                        rect: Rect.zero(),
                    };
                    _.drag_active = false;
                    _.drag_target = NO_KEY;
                } else if (!was_pressed.isNone() && decoded.button == was_btn && was_pressed.eql(hit_target)) {
                    tr.click_fired = true;
                    tr.click_count = _.click_count;
                    tr.click_target = was_pressed;
                    tr.click_button = was_btn;
                }
                _.pressed = NO_KEY;
                if (_.releaseCapture()) tr.capture_changed = true;
                if (!hit_target.eql(_.hovered)) {
                    _.hovered = hit_target;
                    _.hover_gen += 1;
                    tr.hover_changed = true;
                }
                tr.needs_paint = true;
            },
            .Wheel => {
                _.mods = decoded.mods;
                _.scroll_phase = decoded.phase;
                _.scroll_momentum = decoded.momentum_phase;
                _.scroll_precise = decoded.precise;
                if (!hit_target.isNone()) _.scroll_target = hit_target;
                let sdx = if (isFiniteF32(decoded.dx)) decoded.dx else 0.0;
                let sdy = if (isFiniteF32(decoded.dy)) decoded.dy else 0.0;
                // Translate Shift + vertical wheel into horizontal scrolling when dx == 0.
                if (_.shift_scroll_horizontal && decoded.mods.shift && sdx == 0.0 && sdy != 0.0) {
                    sdx = sdy;
                    sdy = 0.0;
                }
                _.scroll_accum_x += sdx;
                _.scroll_accum_y += sdy;
                tr.scroll_fired = true;
                tr.scroll_dx = sdx;
                tr.scroll_dy = sdy;
                tr.scroll_phase = decoded.phase;
                tr.scroll_momentum = decoded.momentum_phase;
                tr.scroll_precise = decoded.precise;
                tr.needs_paint = true;
                if (decoded.phase.isTerminal() && !decoded.momentum_phase.isActive()) {
                    _.scroll_target = NO_KEY;
                }
            },
            .Key => {
                _.mods = decoded.mods;
                if (hk_id := _.matchLocalHotkey(decoded.key, decoded.mods)) {
                    _.last_hotkey_id = hk_id;
                    _.hotkey_fires += 1;
                    tr.hotkey_fired = true;
                    tr.hotkey_id = hk_id;
                    tr.needs_paint = true;
                } else {
                    const ek = editKeyOn(decoded.key, decoded.mods, mac_platform);
                    tr.edit_action = ek.kind;
                    if (decoded.key.kind == KeyKind.Tab) {
                        _.focus_visible = true;
                        tr.needs_paint = true;
                    }
                }
            },
            .KeyUp => {
                _.mods = decoded.mods;
            },
            .ModsChange => {
                _.mods = decoded.mods;
            },
            .Cancel => {
                // Window blur / cancel: cancel active drag, clear press/capture, save focus, cancel IME.
                _.window_focused = false;
                if (_.drag_active) {
                    tr.has_drag = true;
                    tr.drag_event = DragEvent{
                        kind: DragKind.Cancel,
                        x: _.drag_last_x,
                        y: _.drag_last_y,
                        start_x: _.drag_origin_x,
                        start_y: _.drag_origin_y,
                        dx: 0.0,
                        dy: 0.0,
                        rect: Rect.zero(),
                    };
                    _.drag_active = false;
                    _.drag_target = NO_KEY;
                }
                _.pressed = NO_KEY;
                if (_.releaseCapture()) tr.capture_changed = true;
                if (!_.focused.isNone()) {
                    _.saved_focus_on_blur = _.focused;
                    _.focused = NO_KEY;
                    tr.focus_changed = true;
                }
                if (_.cancelIme()) tr.ime_preedit_changed = true;
                tr.needs_paint = true;
            },
            .FocusWindow => {
                _.window_focused = true;
                if (_.focused.isNone() && !_.saved_focus_on_blur.isNone()) {
                    _.focused = _.saved_focus_on_blur;
                    _.saved_focus_on_blur = NO_KEY;
                    tr.focus_changed = true;
                    tr.needs_paint = true;
                }
            },
            .Activate, .VoiceTarget => {
                tr.click_fired = true;
                tr.click_count = 1;
                tr.click_target = decoded.target;
                tr.click_button = Button.Left;
                tr.needs_paint = true;
            },
            .FocusTarget => {
                if (_.setFocus(decoded.target, true)) {
                    tr.focus_changed = true;
                    tr.needs_paint = true;
                }
            },
            .Preedit, .Commit => {},
            .Quit => { tr.quit_requested = true; },
        }
        return tr;
    }

    fn applyImeDecoded(*_, d: DecodedInput, tr: *WindowInputTransition): void ! RaiiColError {
        if (d.kind == DecodedInputKind.Preedit) {
            _.ime_preedit.clearRetainingCapacity();
            if (d.text.len > 0) {
                _.ime_preedit.appendSlice(d.text)?;
                _.ime_composing = true;
                _.ime_cursor_start = d.cursor_start;
                _.ime_cursor_end = d.cursor_end;
            } else {
                _.ime_composing = false;
                _.ime_cursor_start = 0;
                _.ime_cursor_end = 0;
            }
            tr.ime_preedit_changed = true;
            tr.needs_paint = true;
        } else if (d.kind == DecodedInputKind.Commit) {
            _.ime_last_commit.clearRetainingCapacity();
            if (d.text.len > 0) _.ime_last_commit.appendSlice(d.text)?;
            _.ime_last_composed = d.composed;
            _.ime_commit_count += 1;
            if (d.composed) {
                _.ime_composing = false;
                _.ime_preedit.clearRetainingCapacity();
                _.ime_cursor_start = 0;
                _.ime_cursor_end = 0;
            }
            tr.ime_committed = true;
            tr.ime_composed = d.composed;
            tr.needs_paint = true;
        }
    }

    fn resetScrollAccum(*_) {
        _.scroll_accum_x = 0.0;
        _.scroll_accum_y = 0.0;
    }

    fn deinit(*_) {
        _.ime_preedit.deinit();
        _.ime_last_commit.deinit();
        _.hotkeys.deinit();
    }
    ~init() { _.deinit(); }
}
