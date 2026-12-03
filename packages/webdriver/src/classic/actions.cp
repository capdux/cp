// W3C WebDriver Classic Actions Multi-Source Tick State Machine.
// Aligned with W3C WebDriver §15 Actions and moli-protocol-webdriver-classic/src/actions.rs.
// Supports key, pointer (mouse / pen / touch), wheel, and none input sources;
// multi-source tick synchronization; viewport bounds checking; touch coalescing;
// and reverse-order releaseActions().

import {
    ClassicError,
    ClassicErrorCode,
    strEq,
} from "./errors.cp";

import {
    ClassicWebDriverKey,
    decodeUtf8At,
    parseSingleWebDriverKey,
    webdriverKeyForCodepoint,
} from "./keys.cp";

pub const MAX_ACTION_SOURCES: usize = 16;
pub const MAX_ACTIONS_PER_SOURCE: usize = 32;
pub const MAX_TICKS: usize = 32;
pub const MAX_EVENTS_PER_TICK: usize = 32;
pub const MAX_PRESSED_KEYS: usize = 32;
pub const MAX_CANCEL_ENTRIES: usize = 64;
pub const MAX_ELEMENT_ORIGINS: usize = 32;
pub const MAX_TOUCH_POINTS: usize = 8;

@[Copy, Clone, PartialEq, Debug, Hash]
pub struct ClassicViewportPoint {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
}

@[Copy, Clone, PartialEq, Debug, Hash]
pub struct ClassicViewportBounds {
    pub width: f64 = 1920.0,
    pub height: f64 = 1080.0,

    pub fn contains(pt: ClassicViewportPoint): bool {
        return pt.x >= 0.0 && pt.x <= _.width && pt.y >= 0.0 && pt.y <= _.height;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicElementOriginEntry {
    pub element_id: string = "",
    pub point: ClassicViewportPoint = ClassicViewportPoint{},
}

@[Copy, Clone, PartialEq, Debug, Hash]
pub struct ClassicElementOriginMap {
    entries: [MAX_ELEMENT_ORIGINS]ClassicElementOriginEntry,
    len: usize,

    pub static fn init(): ClassicElementOriginMap {
        const empty = ClassicElementOriginEntry{
            element_id: "",
            point: ClassicViewportPoint{ x: 0.0, y: 0.0 },
        };
        return ClassicElementOriginMap{
            entries: [empty; MAX_ELEMENT_ORIGINS],
            len: 0,
        };
    }

    pub fn set(*_, element_id: string, x: f64, y: f64): bool {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (strEq(_.entries[i].element_id, element_id)) {
                _.entries[i].point = ClassicViewportPoint{ x: x, y: y };
                return true;
            }
        }
        if (_.len >= MAX_ELEMENT_ORIGINS) return false;
        _.entries[_.len] = ClassicElementOriginEntry{
            element_id: element_id,
            point: ClassicViewportPoint{ x: x, y: y },
        };
        _.len += 1;
        return true;
    }

    pub fn get(element_id: string): ClassicViewportPoint? {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (strEq(_.entries[i].element_id, element_id)) {
                return _.entries[i].point;
            }
        }
        return null;
    }
}

/// Input source kind.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassicInputSourceKind {
    None,
    Key,
    Pointer,
    Wheel,
}

/// Pointer subtype.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassicPointerType {
    Mouse,
    Pen,
    Touch,
}

pub fn parsePointerType(s: string): ClassicPointerType? {
    if (strEq(s, "mouse")) return ClassicPointerType.Mouse;
    if (strEq(s, "pen")) return ClassicPointerType.Pen;
    if (strEq(s, "touch")) return ClassicPointerType.Touch;
    return null;
}

/// Pointer/wheel coordinate origin.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassicActionOriginKind {
    Viewport,
    Pointer,
    Element,
}

/// Action step type within an input source.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassicActionStepKind {
    Pause,
    KeyDown,
    KeyUp,
    PointerMove,
    PointerDown,
    PointerUp,
    Scroll,
}

/// Declarative action step inside a source sequence.
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct ClassicActionStep {
    pub kind: ClassicActionStepKind = ClassicActionStepKind.Pause,
    pub duration_ms: u64 = 0,
    // Key action
    pub key_value: string = "",
    // Pointer / Wheel action
    pub origin_kind: ClassicActionOriginKind = ClassicActionOriginKind.Viewport,
    pub origin_element_id: string = "",
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub button: i32 = 0,
    pub pressure: f64 = 0.5,
    pub tilt_x: f64 = 0.0,
    pub tilt_y: f64 = 0.0,
    pub twist: f64 = 0.0,
    // Wheel delta
    pub delta_x: f64 = 0.0,
    pub delta_y: f64 = 0.0,

    pub static fn pause(duration_ms: u64): ClassicActionStep {
        return ClassicActionStep{
            kind: ClassicActionStepKind.Pause,
            duration_ms: duration_ms,
        };
    }

    pub static fn keyDown(value: string): ClassicActionStep {
        return ClassicActionStep{
            kind: ClassicActionStepKind.KeyDown,
            key_value: value,
        };
    }

    pub static fn keyUp(value: string): ClassicActionStep {
        return ClassicActionStep{
            kind: ClassicActionStepKind.KeyUp,
            key_value: value,
        };
    }

    pub static fn pointerMove(origin: ClassicActionOriginKind, x: f64, y: f64, duration_ms: u64): ClassicActionStep {
        return ClassicActionStep{
            kind: ClassicActionStepKind.PointerMove,
            duration_ms: duration_ms,
            origin_kind: origin,
            x: x,
            y: y,
        };
    }

    pub static fn pointerMoveElement(element_id: string, x: f64, y: f64, duration_ms: u64): ClassicActionStep {
        return ClassicActionStep{
            kind: ClassicActionStepKind.PointerMove,
            duration_ms: duration_ms,
            origin_kind: ClassicActionOriginKind.Element,
            origin_element_id: element_id,
            x: x,
            y: y,
        };
    }

    pub static fn pointerDown(button: i32): ClassicActionStep {
        return ClassicActionStep{
            kind: ClassicActionStepKind.PointerDown,
            button: button,
        };
    }

    pub static fn pointerUp(button: i32): ClassicActionStep {
        return ClassicActionStep{
            kind: ClassicActionStepKind.PointerUp,
            button: button,
        };
    }

    pub static fn scroll(origin: ClassicActionOriginKind, x: f64, y: f64, delta_x: f64, delta_y: f64, duration_ms: u64): ClassicActionStep {
        return ClassicActionStep{
            kind: ClassicActionStepKind.Scroll,
            duration_ms: duration_ms,
            origin_kind: origin,
            x: x,
            y: y,
            delta_x: delta_x,
            delta_y: delta_y,
        };
    }
}

/// An input source sequence passed to `performActionsTicks`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicActionSourceSpec {
    pub id: string = "",
    pub kind: ClassicInputSourceKind = ClassicInputSourceKind.None,
    pub pointer_type: ClassicPointerType = ClassicPointerType.Mouse,
    pub steps: [MAX_ACTIONS_PER_SOURCE]ClassicActionStep,
    pub len: usize = 0,

    pub static fn init(id: string, kind: ClassicInputSourceKind, pointer_type: ClassicPointerType): ClassicActionSourceSpec {
        return ClassicActionSourceSpec{
            id: id,
            kind: kind,
            pointer_type: pointer_type,
            steps: [ClassicActionStep{}; MAX_ACTIONS_PER_SOURCE],
            len: 0,
        };
    }

    pub fn push(*_, step: ClassicActionStep): bool {
        if (_.len >= MAX_ACTIONS_PER_SOURCE) return false;
        _.steps[_.len] = step;
        _.len += 1;
        return true;
    }
}

/// Dispatched input event kind produced by the state machine.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassicInputEventKind {
    KeyDown,
    KeyUp,
    MouseMove,
    MouseDown,
    MouseUp,
    Wheel,
    TouchStart,
    TouchMove,
    TouchEnd,
}

@[Copy, Clone, PartialEq, Debug, Hash]
pub struct ClassicTouchPoint {
    pub id: i32 = 0,
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
}

/// Protocol-neutral input event emitted by a tick or releaseActions.
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct ClassicInputEvent {
    pub kind: ClassicInputEventKind = ClassicInputEventKind.KeyDown,
    pub source_id: string = "",
    // Key fields
    pub key: string = "",
    pub code: string = "",
    pub text: string = "",
    pub location: u32 = 0,
    pub modifiers: u8 = 0,
    pub auto_repeat: bool = false,
    // Mouse / Pointer / Wheel fields
    pub pointer_type: ClassicPointerType = ClassicPointerType.Mouse,
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub button: i32 = 0,
    pub buttons: i32 = 0,
    pub click_count: i32 = 0,
    pub pressure: f64 = 0.0,
    pub delta_x: f64 = 0.0,
    pub delta_y: f64 = 0.0,
    // Coalesced touch points
    pub touch_points: [MAX_TOUCH_POINTS]ClassicTouchPoint = [ClassicTouchPoint{}; MAX_TOUCH_POINTS],
    pub touch_points_len: usize = 0,
}

/// A synchronized tick across all input sources.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicActionTick {
    pub events: [MAX_EVENTS_PER_TICK]ClassicInputEvent,
    pub len: usize = 0,
    pub duration_ms: u64 = 0,

    pub static fn init(): ClassicActionTick {
        return ClassicActionTick{
            events: [ClassicInputEvent{}; MAX_EVENTS_PER_TICK],
            len: 0,
            duration_ms: 0,
        };
    }

    pub fn pushEvent(*_, ev: ClassicInputEvent) {
        if (_.len < MAX_EVENTS_PER_TICK) {
            _.events[_.len] = ev;
            _.len += 1;
        }
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicPerformActionsResult {
    pub ok: bool = false,
    pub ticks: [MAX_TICKS]ClassicActionTick,
    pub tick_count: usize = 0,
    pub err: ClassicError = ClassicError{
        code: ClassicErrorCode.UnknownError,
        message: "",
        stacktrace: "",
        has_data: false,
        data_json: "",
    },

    pub static fn failure(e: ClassicError): ClassicPerformActionsResult {
        return ClassicPerformActionsResult{
            ok: false,
            ticks: [ClassicActionTick.init(); MAX_TICKS],
            tick_count: 0,
            err: e,
        };
    }
}

/// Button code -> W3C pointer buttons bitmask.
pub fn pointerButtonMask(button: i32): i32 {
    if (button == 0) return 1;
    if (button == 1) return 4;
    if (button == 2) return 2;
    if (button == 3) return 8;
    if (button == 4) return 16;
    return 0;
}

/// Internal persistent state for a key source.
struct KeySourceState {
    active: bool = false,
    id: string = "",
    pressed_keys: [MAX_PRESSED_KEYS]ClassicWebDriverKey = [ClassicWebDriverKey{}; MAX_PRESSED_KEYS],
    pressed_active: [MAX_PRESSED_KEYS]bool = [false; MAX_PRESSED_KEYS],
    modifiers: u8 = 0,
}

/// Internal persistent state for a pointer source.
struct PointerSourceState {
    active: bool = false,
    id: string = "",
    pointer_type: ClassicPointerType = ClassicPointerType.Mouse,
    x: f64 = 0.0,
    y: f64 = 0.0,
    buttons: i32 = 0,
    has_touch_id: bool = false,
    touch_id: i32 = 0,
    click_count: i32 = 0,
    has_last_click: bool = false,
    last_click_x: f64 = 0.0,
    last_click_y: f64 = 0.0,
    last_click_button: i32 = 0,
}

enum CancelEntryKind {
    Key,
    Pointer,
    Touch,
}

struct CancelEntry {
    kind: CancelEntryKind = CancelEntryKind.Key,
    source_id: string = "",
    key: ClassicWebDriverKey = ClassicWebDriverKey{},
    button: i32 = 0,
}

/// Session-scoped W3C Actions state machine.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicActionState {
    key_sources: [MAX_ACTION_SOURCES]KeySourceState,
    pointer_sources: [MAX_ACTION_SOURCES]PointerSourceState,
    wheel_source_ids: [MAX_ACTION_SOURCES]string,
    wheel_source_len: usize,
    none_source_ids: [MAX_ACTION_SOURCES]string,
    none_source_len: usize,
    next_touch_id: i32,
    cancel_list: [MAX_CANCEL_ENTRIES]CancelEntry,
    cancel_len: usize,

    pub static fn init(): ClassicActionState {
        return ClassicActionState{
            key_sources: [KeySourceState{}; MAX_ACTION_SOURCES],
            pointer_sources: [PointerSourceState{}; MAX_ACTION_SOURCES],
            wheel_source_ids: [""; MAX_ACTION_SOURCES],
            wheel_source_len: 0,
            none_source_ids: [""; MAX_ACTION_SOURCES],
            none_source_len: 0,
            next_touch_id: 0,
            cancel_list: [CancelEntry{}; MAX_CANCEL_ENTRIES],
            cancel_len: 0,
        };
    }

    pub fn cloneState(): ClassicActionState {
        return ClassicActionState{
            key_sources: _.key_sources,
            pointer_sources: _.pointer_sources,
            wheel_source_ids: _.wheel_source_ids,
            wheel_source_len: _.wheel_source_len,
            none_source_ids: _.none_source_ids,
            none_source_len: _.none_source_len,
            next_touch_id: _.next_touch_id,
            cancel_list: _.cancel_list,
            cancel_len: _.cancel_len,
        };
    }

    pub fn copyFrom(*_, other: ClassicActionState) {
        _.key_sources = other.key_sources;
        _.pointer_sources = other.pointer_sources;
        _.wheel_source_ids = other.wheel_source_ids;
        _.wheel_source_len = other.wheel_source_len;
        _.none_source_ids = other.none_source_ids;
        _.none_source_len = other.none_source_len;
        _.next_touch_id = other.next_touch_id;
        _.cancel_list = other.cancel_list;
        _.cancel_len = other.cancel_len;
    }

    pub fn reset(*_) {
        _.copyFrom(ClassicActionState.init());
    }

    pub fn cancelCount(): usize {
        return _.cancel_len;
    }

    fn findKeySource(id: string): usize? {
        let i: usize = 0;
        while (i < MAX_ACTION_SOURCES) : (i += 1) {
            if (_.key_sources[i].active && strEq(_.key_sources[i].id, id)) return i;
        }
        return null;
    }

    fn findPointerSource(id: string): usize? {
        let i: usize = 0;
        while (i < MAX_ACTION_SOURCES) : (i += 1) {
            if (_.pointer_sources[i].active && strEq(_.pointer_sources[i].id, id)) return i;
        }
        return null;
    }

    fn hasWheelSource(id: string): bool {
        let i: usize = 0;
        while (i < _.wheel_source_len) : (i += 1) {
            if (strEq(_.wheel_source_ids[i], id)) return true;
        }
        return false;
    }

    fn hasNoneSource(id: string): bool {
        let i: usize = 0;
        while (i < _.none_source_len) : (i += 1) {
            if (strEq(_.none_source_ids[i], id)) return true;
        }
        return false;
    }

    fn ensureKeySource(*_, id: string): usize? {
        const existing = _.findKeySource(id);
        if (existing != null) return existing;
        let i: usize = 0;
        while (i < MAX_ACTION_SOURCES) : (i += 1) {
            if (!_.key_sources[i].active) {
                _.key_sources[i] = KeySourceState{
                    active: true,
                    id: id,
                };
                return i;
            }
        }
        return null;
    }

    fn ensurePointerSource(*_, id: string, ptype: ClassicPointerType): usize? {
        const existing = _.findPointerSource(id);
        if (existing != null) return existing;
        let i: usize = 0;
        while (i < MAX_ACTION_SOURCES) : (i += 1) {
            if (!_.pointer_sources[i].active) {
                let tid: i32 = 0;
                let has_tid = false;
                if (ptype == ClassicPointerType.Touch) {
                    tid = _.next_touch_id;
                    _.next_touch_id += 1;
                    has_tid = true;
                }
                _.pointer_sources[i] = PointerSourceState{
                    active: true,
                    id: id,
                    pointer_type: ptype,
                    x: 0.0,
                    y: 0.0,
                    buttons: 0,
                    has_touch_id: has_tid,
                    touch_id: tid,
                };
                return i;
            }
        }
        return null;
    }

    fn ensureWheelSource(*_, id: string) {
        if (_.hasWheelSource(id)) return;
        if (_.wheel_source_len < MAX_ACTION_SOURCES) {
            _.wheel_source_ids[_.wheel_source_len] = id;
            _.wheel_source_len += 1;
        }
    }

    fn ensureNoneSource(*_, id: string) {
        if (_.hasNoneSource(id)) return;
        if (_.none_source_len < MAX_ACTION_SOURCES) {
            _.none_source_ids[_.none_source_len] = id;
            _.none_source_len += 1;
        }
    }

    fn pushCancel(*_, entry: CancelEntry) {
        if (_.cancel_len < MAX_CANCEL_ENTRIES) {
            _.cancel_list[_.cancel_len] = entry;
            _.cancel_len += 1;
        }
    }

    /// Inspect current pointer position for testing / diagnostics.
    pub fn pointerPosition(id: string): ClassicViewportPoint? {
        const idx = _.findPointerSource(id);
        if (idx == null) return null;
        return ClassicViewportPoint{
            x: _.pointer_sources[idx.?].x,
            y: _.pointer_sources[idx.?].y,
        };
    }

    /// Inspect current pointer pressed buttons bitmask.
    pub fn pointerButtons(id: string): i32? {
        const idx = _.findPointerSource(id);
        if (idx == null) return null;
        return _.pointer_sources[idx.?].buttons;
    }

    /// Inspect current key source modifier bitmask.
    pub fn keyModifiers(id: string): u8? {
        const idx = _.findKeySource(id);
        if (idx == null) return null;
        return _.key_sources[idx.?].modifiers;
    }
}

fn keySourceIsPressed(ks: KeySourceState, key_name: string): bool {
    let i: usize = 0;
    while (i < MAX_PRESSED_KEYS) : (i += 1) {
        if (ks.pressed_active[i] && strEq(ks.pressed_keys[i].key, key_name)) {
            return true;
        }
    }
    return false;
}

fn keySourceSetPressed(ks: *KeySourceState, k: ClassicWebDriverKey) {
    let i: usize = 0;
    while (i < MAX_PRESSED_KEYS) : (i += 1) {
        if (ks.pressed_active[i] && strEq(ks.pressed_keys[i].key, k.key)) {
            ks.pressed_keys[i] = k;
            return;
        }
    }
    let j: usize = 0;
    while (j < MAX_PRESSED_KEYS) : (j += 1) {
        if (!ks.pressed_active[j]) {
            ks.pressed_active[j] = true;
            ks.pressed_keys[j] = k;
            return;
        }
    }
}

fn keySourceRemovePressed(ks: *KeySourceState, key_name: string): bool {
    let i: usize = 0;
    while (i < MAX_PRESSED_KEYS) : (i += 1) {
        if (ks.pressed_active[i] && strEq(ks.pressed_keys[i].key, key_name)) {
            ks.pressed_active[i] = false;
            return true;
        }
    }
    return false;
}

fn isTouchEventKind(k: ClassicInputEventKind): bool {
    return k == ClassicInputEventKind.TouchStart
        || k == ClassicInputEventKind.TouchMove
        || k == ClassicInputEventKind.TouchEnd;
}

/// Coalesce consecutive touch events of the same type within a single tick.
fn coalesceTickTouchEvents(tick: ClassicActionTick): ClassicActionTick {
    let has_touch = false;
    let i: usize = 0;
    while (i < tick.len) : (i += 1) {
        if (isTouchEventKind(tick.events[i].kind)) {
            has_touch = true;
            break;
        }
    }
    if (!has_touch) return tick;

    let out = ClassicActionTick.init();
    out.duration_ms = tick.duration_ms;

    let j: usize = 0;
    while (j < tick.len) : (j += 1) {
        const ev = tick.events[j];
        if (isTouchEventKind(ev.kind) && out.len > 0 && out.events[out.len - 1].kind == ev.kind) {
            let last_idx = out.len - 1;
            let tp_idx: usize = 0;
            while (tp_idx < ev.touch_points_len) : (tp_idx += 1) {
                if (out.events[last_idx].touch_points_len < MAX_TOUCH_POINTS) {
                    const dst = out.events[last_idx].touch_points_len;
                    out.events[last_idx].touch_points[dst] = ev.touch_points[tp_idx];
                    out.events[last_idx].touch_points_len += 1;
                }
            }
        } else {
            out.pushEvent(ev);
        }
    }
    return out;
}

/// Execute a batch of W3C WebDriver Classic action sources in lockstep ticks,
/// updating `state` atomically on success (invalid arguments leave `state` unchanged).
pub fn performActionsTicks(
    sources: []const ClassicActionSourceSpec,
    origins: ClassicElementOriginMap,
    viewport: ClassicViewportBounds?,
    state: *ClassicActionState,
): ClassicPerformActionsResult {
    if (sources.len > MAX_ACTION_SOURCES) {
        return ClassicPerformActionsResult.failure(
            ClassicError.init(ClassicErrorCode.InvalidArgument, "too many action sources"),
        );
    }

    // Clone state for transactional execution
    let working = state.cloneState();

    // 1. Validate unique source IDs, source-type consistency, and pointerType consistency
    let i: usize = 0;
    while (i < sources.len) : (i += 1) {
        const src = sources[i];
        if (src.id.len == 0) {
            return ClassicPerformActionsResult.failure(
                ClassicError.init(ClassicErrorCode.InvalidArgument, "action source id must not be empty"),
            );
        }
        // Duplicate ID in the same performActions call
        let k: usize = 0;
        while (k < i) : (k += 1) {
            if (strEq(sources[k].id, src.id)) {
                return ClassicPerformActionsResult.failure(
                    ClassicError.init(ClassicErrorCode.InvalidArgument, "action source id must be unique"),
                );
            }
        }
        // Cross-type conflict with existing session state
        if (src.kind == ClassicInputSourceKind.Key) {
            if (working.findPointerSource(src.id) != null || working.hasWheelSource(src.id) || working.hasNoneSource(src.id)) {
                return ClassicPerformActionsResult.failure(
                    ClassicError.init(ClassicErrorCode.InvalidArgument, "action source id is already used by a different source type"),
                );
            }
            const idx = working.ensureKeySource(src.id);
            if (idx == null) {
                return ClassicPerformActionsResult.failure(
                    ClassicError.init(ClassicErrorCode.InvalidArgument, "too many key sources"),
                );
            }
        } else if (src.kind == ClassicInputSourceKind.Pointer) {
            if (working.findKeySource(src.id) != null || working.hasWheelSource(src.id) || working.hasNoneSource(src.id)) {
                return ClassicPerformActionsResult.failure(
                    ClassicError.init(ClassicErrorCode.InvalidArgument, "action source id is already used by a different source type"),
                );
            }
            const existing = working.findPointerSource(src.id);
            if (existing != null && working.pointer_sources[existing.?].pointer_type != src.pointer_type) {
                return ClassicPerformActionsResult.failure(
                    ClassicError.init(ClassicErrorCode.InvalidArgument, "pointerType must match the existing pointer source"),
                );
            }
            const idx = working.ensurePointerSource(src.id, src.pointer_type);
            if (idx == null) {
                return ClassicPerformActionsResult.failure(
                    ClassicError.init(ClassicErrorCode.InvalidArgument, "too many pointer sources"),
                );
            }
        } else if (src.kind == ClassicInputSourceKind.Wheel) {
            if (working.findKeySource(src.id) != null || working.findPointerSource(src.id) != null || working.hasNoneSource(src.id)) {
                return ClassicPerformActionsResult.failure(
                    ClassicError.init(ClassicErrorCode.InvalidArgument, "action source id is already used by a different source type"),
                );
            }
            working.ensureWheelSource(src.id);
        } else {
            if (working.findKeySource(src.id) != null || working.findPointerSource(src.id) != null || working.hasWheelSource(src.id)) {
                return ClassicPerformActionsResult.failure(
                    ClassicError.init(ClassicErrorCode.InvalidArgument, "action source id is already used by a different source type"),
                );
            }
            working.ensureNoneSource(src.id);
        }
    }

    // 2. Compute max_ticks
    let max_ticks: usize = 0;
    i = 0;
    while (i < sources.len) : (i += 1) {
        if (sources[i].len > max_ticks) {
            max_ticks = sources[i].len;
        }
    }
    if (max_ticks > MAX_TICKS) {
        return ClassicPerformActionsResult.failure(
            ClassicError.init(ClassicErrorCode.InvalidArgument, "too many action ticks"),
        );
    }

    let result = ClassicPerformActionsResult{
        ok: true,
        ticks: [ClassicActionTick.init(); MAX_TICKS],
        tick_count: 0,
        err: ClassicError.init(ClassicErrorCode.UnknownError, ""),
    };

    // 3. Synchronized tick dispatch
    let t: usize = 0;
    while (t < max_ticks) : (t += 1) {
        let tick = ClassicActionTick.init();
        let s: usize = 0;
        while (s < sources.len) : (s += 1) {
            const src = sources[s];
            if (t >= src.len) continue;
            const step = src.steps[t];
            if (step.duration_ms > tick.duration_ms) {
                tick.duration_ms = step.duration_ms;
            }

            if (step.kind == ClassicActionStepKind.Pause) {
                continue;
            }

            if (src.kind == ClassicInputSourceKind.None) {
                return ClassicPerformActionsResult.failure(
                    ClassicError.init(ClassicErrorCode.InvalidArgument, "unsupported none action type"),
                );
            }

            if (src.kind == ClassicInputSourceKind.Key) {
                const kidx = working.findKeySource(src.id).?;
                if (step.kind == ClassicActionStepKind.KeyDown) {
                    const parsed = parseSingleWebDriverKey(step.key_value);
                    if (parsed == null) {
                        return ClassicPerformActionsResult.failure(
                            ClassicError.init(ClassicErrorCode.InvalidArgument, "value must be a single character"),
                        );
                    }
                    const wdkey = parsed.?;
                    const auto_repeat = keySourceIsPressed(working.key_sources[kidx], wdkey.key);
                    working.pushCancel(CancelEntry{
                        kind: CancelEntryKind.Key,
                        source_id: src.id,
                        key: wdkey,
                        button: 0,
                    });
                    if (wdkey.modifier_mask != 0) {
                        working.key_sources[kidx].modifiers |= wdkey.modifier_mask;
                    }
                    keySourceSetPressed(&working.key_sources[kidx], wdkey);
                    const mods = working.key_sources[kidx].modifiers;
                    tick.pushEvent(ClassicInputEvent{
                        kind: ClassicInputEventKind.KeyDown,
                        source_id: src.id,
                        key: wdkey.eventKey(mods),
                        code: wdkey.code,
                        text: wdkey.inputText(mods),
                        location: wdkey.location,
                        modifiers: mods,
                        auto_repeat: auto_repeat,
                    });
                } else if (step.kind == ClassicActionStepKind.KeyUp) {
                    const parsed = parseSingleWebDriverKey(step.key_value);
                    if (parsed == null) {
                        return ClassicPerformActionsResult.failure(
                            ClassicError.init(ClassicErrorCode.InvalidArgument, "value must be a single character"),
                        );
                    }
                    const wdkey = parsed.?;
                    * = keySourceRemovePressed(&working.key_sources[kidx], wdkey.key);
                    if (wdkey.modifier_mask != 0) {
                        working.key_sources[kidx].modifiers &= ~wdkey.modifier_mask;
                    }
                    const mods = working.key_sources[kidx].modifiers;
                    tick.pushEvent(ClassicInputEvent{
                        kind: ClassicInputEventKind.KeyUp,
                        source_id: src.id,
                        key: wdkey.eventKey(mods),
                        code: wdkey.code,
                        text: "",
                        location: wdkey.location,
                        modifiers: mods,
                        auto_repeat: false,
                    });
                } else {
                    return ClassicPerformActionsResult.failure(
                        ClassicError.init(ClassicErrorCode.InvalidArgument, "unsupported key action type"),
                    );
                }
            } else if (src.kind == ClassicInputSourceKind.Pointer) {
                const pidx = working.findPointerSource(src.id).?;
                if (step.kind == ClassicActionStepKind.PointerMove) {
                    let target_x = step.x;
                    let target_y = step.y;
                    if (step.origin_kind == ClassicActionOriginKind.Pointer) {
                        target_x = working.pointer_sources[pidx].x + step.x;
                        target_y = working.pointer_sources[pidx].y + step.y;
                    } else if (step.origin_kind == ClassicActionOriginKind.Element) {
                        const orig = origins.get(step.origin_element_id);
                        if (orig == null) {
                            return ClassicPerformActionsResult.failure(
                                ClassicError.init(ClassicErrorCode.NoSuchElement, "origin element not found"),
                            );
                        }
                        target_x = orig.?.x + step.x;
                        target_y = orig.?.y + step.y;
                    }
                    if (viewport != null && !viewport.?.contains(ClassicViewportPoint{ x: target_x, y: target_y })) {
                        return ClassicPerformActionsResult.failure(
                            ClassicError.init(ClassicErrorCode.MoveTargetOutOfBounds, "move target out of bounds"),
                        );
                    }
                    working.pointer_sources[pidx].x = target_x;
                    working.pointer_sources[pidx].y = target_y;
                    if (working.pointer_sources[pidx].pointer_type == ClassicPointerType.Touch) {
                        if (working.pointer_sources[pidx].buttons != 0) {
                            let ev = ClassicInputEvent{
                                kind: ClassicInputEventKind.TouchMove,
                                source_id: src.id,
                                pointer_type: ClassicPointerType.Touch,
                                x: target_x,
                                y: target_y,
                            };
                            ev.touch_points[0] = ClassicTouchPoint{
                                id: working.pointer_sources[pidx].touch_id,
                                x: target_x,
                                y: target_y,
                            };
                            ev.touch_points_len = 1;
                            tick.pushEvent(ev);
                        }
                    } else {
                        const eff_pressure = if (working.pointer_sources[pidx].buttons == 0) 0.0 else step.pressure;
                        tick.pushEvent(ClassicInputEvent{
                            kind: ClassicInputEventKind.MouseMove,
                            source_id: src.id,
                            pointer_type: working.pointer_sources[pidx].pointer_type,
                            x: target_x,
                            y: target_y,
                            button: 0,
                            buttons: working.pointer_sources[pidx].buttons,
                            pressure: eff_pressure,
                        });
                    }
                } else if (step.kind == ClassicActionStepKind.PointerDown) {
                    if (working.pointer_sources[pidx].pointer_type == ClassicPointerType.Touch) {
                        if (working.pointer_sources[pidx].buttons == 0) {
                            working.pushCancel(CancelEntry{
                                kind: CancelEntryKind.Touch,
                                source_id: src.id,
                            });
                        }
                        working.pointer_sources[pidx].buttons = 1;
                        let ev = ClassicInputEvent{
                            kind: ClassicInputEventKind.TouchStart,
                            source_id: src.id,
                            pointer_type: ClassicPointerType.Touch,
                            x: working.pointer_sources[pidx].x,
                            y: working.pointer_sources[pidx].y,
                        };
                        ev.touch_points[0] = ClassicTouchPoint{
                            id: working.pointer_sources[pidx].touch_id,
                            x: working.pointer_sources[pidx].x,
                            y: working.pointer_sources[pidx].y,
                        };
                        ev.touch_points_len = 1;
                        tick.pushEvent(ev);
                    } else {
                        if (step.button < 0) {
                            return ClassicPerformActionsResult.failure(
                                ClassicError.init(ClassicErrorCode.InvalidArgument, "button must be a non-negative integer"),
                            );
                        }
                        const mask = pointerButtonMask(step.button);
                        if ((working.pointer_sources[pidx].buttons & mask) == 0) {
                            working.pushCancel(CancelEntry{
                                kind: CancelEntryKind.Pointer,
                                source_id: src.id,
                                button: step.button,
                            });
                        }
                        working.pointer_sources[pidx].buttons |= mask;
                        let click_count: i32 = 1;
                        if (step.button == 0
                            && working.pointer_sources[pidx].has_last_click
                            && working.pointer_sources[pidx].last_click_button == 0
                            && working.pointer_sources[pidx].last_click_x == working.pointer_sources[pidx].x
                            && working.pointer_sources[pidx].last_click_y == working.pointer_sources[pidx].y)
                        {
                            click_count = working.pointer_sources[pidx].click_count + 1;
                        }
                        tick.pushEvent(ClassicInputEvent{
                            kind: ClassicInputEventKind.MouseDown,
                            source_id: src.id,
                            pointer_type: working.pointer_sources[pidx].pointer_type,
                            x: working.pointer_sources[pidx].x,
                            y: working.pointer_sources[pidx].y,
                            button: step.button,
                            buttons: working.pointer_sources[pidx].buttons,
                            click_count: click_count,
                            pressure: step.pressure,
                        });
                    }
                } else if (step.kind == ClassicActionStepKind.PointerUp) {
                    if (working.pointer_sources[pidx].pointer_type == ClassicPointerType.Touch) {
                        if (working.pointer_sources[pidx].buttons != 0) {
                            working.pointer_sources[pidx].buttons = 0;
                            let ev = ClassicInputEvent{
                                kind: ClassicInputEventKind.TouchEnd,
                                source_id: src.id,
                                pointer_type: ClassicPointerType.Touch,
                                x: working.pointer_sources[pidx].x,
                                y: working.pointer_sources[pidx].y,
                            };
                            ev.touch_points[0] = ClassicTouchPoint{
                                id: working.pointer_sources[pidx].touch_id,
                                x: working.pointer_sources[pidx].x,
                                y: working.pointer_sources[pidx].y,
                            };
                            ev.touch_points_len = 1;
                            tick.pushEvent(ev);
                        }
                    } else {
                        if (step.button < 0) {
                            return ClassicPerformActionsResult.failure(
                                ClassicError.init(ClassicErrorCode.InvalidArgument, "button must be a non-negative integer"),
                            );
                        }
                        const mask = pointerButtonMask(step.button);
                        working.pointer_sources[pidx].buttons &= ~mask;
                        let click_count: i32 = 1;
                        if (step.button == 0) {
                            if (working.pointer_sources[pidx].has_last_click
                                && working.pointer_sources[pidx].last_click_button == 0
                                && working.pointer_sources[pidx].last_click_x == working.pointer_sources[pidx].x
                                && working.pointer_sources[pidx].last_click_y == working.pointer_sources[pidx].y)
                            {
                                click_count = working.pointer_sources[pidx].click_count + 1;
                            }
                            working.pointer_sources[pidx].click_count = click_count;
                            working.pointer_sources[pidx].has_last_click = true;
                            working.pointer_sources[pidx].last_click_x = working.pointer_sources[pidx].x;
                            working.pointer_sources[pidx].last_click_y = working.pointer_sources[pidx].y;
                            working.pointer_sources[pidx].last_click_button = 0;
                        } else {
                            working.pointer_sources[pidx].click_count = 0;
                            working.pointer_sources[pidx].has_last_click = false;
                        }
                        tick.pushEvent(ClassicInputEvent{
                            kind: ClassicInputEventKind.MouseUp,
                            source_id: src.id,
                            pointer_type: working.pointer_sources[pidx].pointer_type,
                            x: working.pointer_sources[pidx].x,
                            y: working.pointer_sources[pidx].y,
                            button: step.button,
                            buttons: working.pointer_sources[pidx].buttons,
                            click_count: click_count,
                            pressure: 0.0,
                        });
                    }
                } else {
                    return ClassicPerformActionsResult.failure(
                        ClassicError.init(ClassicErrorCode.InvalidArgument, "unsupported pointer action type"),
                    );
                }
            } else if (src.kind == ClassicInputSourceKind.Wheel) {
                if (step.kind == ClassicActionStepKind.Scroll) {
                    let target_x = step.x;
                    let target_y = step.y;
                    if (step.origin_kind == ClassicActionOriginKind.Pointer) {
                        return ClassicPerformActionsResult.failure(
                            ClassicError.init(ClassicErrorCode.InvalidArgument, "origin must be viewport or an element reference"),
                        );
                    }
                    if (step.origin_kind == ClassicActionOriginKind.Element) {
                        const orig = origins.get(step.origin_element_id);
                        if (orig == null) {
                            return ClassicPerformActionsResult.failure(
                                ClassicError.init(ClassicErrorCode.NoSuchElement, "origin element not found"),
                            );
                        }
                        target_x = orig.?.x + step.x;
                        target_y = orig.?.y + step.y;
                    }
                    if (viewport != null && !viewport.?.contains(ClassicViewportPoint{ x: target_x, y: target_y })) {
                        return ClassicPerformActionsResult.failure(
                            ClassicError.init(ClassicErrorCode.MoveTargetOutOfBounds, "move target out of bounds"),
                        );
                    }
                    tick.pushEvent(ClassicInputEvent{
                        kind: ClassicInputEventKind.Wheel,
                        source_id: src.id,
                        pointer_type: ClassicPointerType.Mouse,
                        x: target_x,
                        y: target_y,
                        delta_x: step.delta_x,
                        delta_y: step.delta_y,
                    });
                } else {
                    return ClassicPerformActionsResult.failure(
                        ClassicError.init(ClassicErrorCode.InvalidArgument, "unsupported wheel action type"),
                    );
                }
            }
        }
        result.ticks[result.tick_count] = coalesceTickTouchEvents(tick);
        result.tick_count += 1;
    }

    // Commit transactional state
    state.copyFrom(working);
    return result;
}

/// Release all currently pressed keys, pointer buttons, and active touches in reverse order
/// (W3C WebDriver §15.7 Release Actions) and reset the session's ClassicActionState.
pub fn releaseActionsCommands(state: *ClassicActionState): ClassicActionTick {
    let tick = ClassicActionTick.init();
    let idx = state.cancel_len;
    while (idx > 0) {
        idx -= 1;
        const cancel = state.cancel_list[idx];
        if (cancel.kind == CancelEntryKind.Key) {
            const kidx = state.findKeySource(cancel.source_id);
            if (kidx == null) continue;
            if (!keySourceRemovePressed(&state.key_sources[kidx.?], cancel.key.key)) {
                continue;
            }
            if (cancel.key.modifier_mask != 0) {
                state.key_sources[kidx.?].modifiers &= ~cancel.key.modifier_mask;
            }
            const mods = state.key_sources[kidx.?].modifiers;
            tick.pushEvent(ClassicInputEvent{
                kind: ClassicInputEventKind.KeyUp,
                source_id: cancel.source_id,
                key: cancel.key.eventKey(mods),
                code: cancel.key.code,
                text: "",
                location: cancel.key.location,
                modifiers: mods,
                auto_repeat: false,
            });
        } else if (cancel.kind == CancelEntryKind.Pointer) {
            const pidx = state.findPointerSource(cancel.source_id);
            if (pidx == null) continue;
            if (state.pointer_sources[pidx.?].pointer_type == ClassicPointerType.Touch) continue;
            const mask = pointerButtonMask(cancel.button);
            if ((state.pointer_sources[pidx.?].buttons & mask) == 0) continue;
            state.pointer_sources[pidx.?].buttons &= ~mask;
            tick.pushEvent(ClassicInputEvent{
                kind: ClassicInputEventKind.MouseUp,
                source_id: cancel.source_id,
                pointer_type: state.pointer_sources[pidx.?].pointer_type,
                x: state.pointer_sources[pidx.?].x,
                y: state.pointer_sources[pidx.?].y,
                button: cancel.button,
                buttons: state.pointer_sources[pidx.?].buttons,
                click_count: 1,
                pressure: 0.0,
            });
        } else if (cancel.kind == CancelEntryKind.Touch) {
            const pidx = state.findPointerSource(cancel.source_id);
            if (pidx == null) continue;
            if (state.pointer_sources[pidx.?].pointer_type != ClassicPointerType.Touch) continue;
            if (state.pointer_sources[pidx.?].buttons == 0) continue;
            state.pointer_sources[pidx.?].buttons = 0;
            let ev = ClassicInputEvent{
                kind: ClassicInputEventKind.TouchEnd,
                source_id: cancel.source_id,
                pointer_type: ClassicPointerType.Touch,
                x: state.pointer_sources[pidx.?].x,
                y: state.pointer_sources[pidx.?].y,
            };
            ev.touch_points[0] = ClassicTouchPoint{
                id: state.pointer_sources[pidx.?].touch_id,
                x: state.pointer_sources[pidx.?].x,
                y: state.pointer_sources[pidx.?].y,
            };
            ev.touch_points_len = 1;
            tick.pushEvent(ev);
        }
    }
    state.reset();
    return coalesceTickTouchEvents(tick);
}

/// Generate low-level key input events for Element Send Keys (supporting U+E000 Null modifier release).
pub fn elementSendKeysInputEvents(text: string): ClassicActionTick {
    let tick = ClassicActionTick.init();
    let pressed_mods: [8]ClassicWebDriverKey = [ClassicWebDriverKey{}; 8];
    let pressed_len: usize = 0;
    let modifiers: u8 = 0;

    let off: usize = 0;
    while (off < text.len) {
        const decoded = decodeUtf8At(text, off);
        if (!decoded.ok || decoded.byte_len == 0) break;
        const slice = text[off..off + decoded.byte_len];
        off += decoded.byte_len;

        // U+E000 Null key releases all currently held modifier keys in reverse order
        if (decoded.codepoint == 0xE000) {
            while (pressed_len > 0) {
                pressed_len -= 1;
                const mk = pressed_mods[pressed_len];
                modifiers &= ~mk.modifier_mask;
                tick.pushEvent(ClassicInputEvent{
                    kind: ClassicInputEventKind.KeyUp,
                    key: mk.key,
                    code: mk.code,
                    location: mk.location,
                    modifiers: modifiers,
                });
            }
            continue;
        }

        const k = webdriverKeyForCodepoint(decoded.codepoint, slice);
        if (k.isModifier()) {
            let already = false;
            let m: usize = 0;
            while (m < pressed_len) : (m += 1) {
                if (strEq(pressed_mods[m].key, k.key)) {
                    already = true;
                    break;
                }
            }
            modifiers |= k.modifier_mask;
            if (!already && pressed_len < 8) {
                pressed_mods[pressed_len] = k;
                pressed_len += 1;
            }
            tick.pushEvent(ClassicInputEvent{
                kind: ClassicInputEventKind.KeyDown,
                key: k.key,
                code: k.code,
                location: k.location,
                modifiers: modifiers,
                auto_repeat: already,
            });
            continue;
        }

        tick.pushEvent(ClassicInputEvent{
            kind: ClassicInputEventKind.KeyDown,
            key: k.eventKey(modifiers),
            code: k.code,
            text: k.inputText(modifiers),
            location: k.location,
            modifiers: modifiers,
        });
        tick.pushEvent(ClassicInputEvent{
            kind: ClassicInputEventKind.KeyUp,
            key: k.eventKey(modifiers),
            code: k.code,
            text: "",
            location: k.location,
            modifiers: modifiers,
        });
    }

    // Release any remaining held modifiers in reverse order
    while (pressed_len > 0) {
        pressed_len -= 1;
        const mk = pressed_mods[pressed_len];
        modifiers &= ~mk.modifier_mask;
        tick.pushEvent(ClassicInputEvent{
            kind: ClassicInputEventKind.KeyUp,
            key: mk.key,
            code: mk.code,
            location: mk.location,
            modifiers: modifiers,
        });
    }
    return tick;
}
