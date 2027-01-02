// packages/chromium-bidi/src/action_timeline.cp
// Deep pure-CP port of `src/bidiMapper/modules/input/ActionDispatcher.js` (1,027L upstream):
// Synchronized multi-source tick timeline, pointer interpolation, touch tracking, viewport bounds checking,
// and shifted key expansion.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BidiException } from "./protocol_errors.cp";
import { InputSourceKind, ActionStepKind, ActionOriginKind, InputActionStep } from "./input_actions.cp";

/// Interpolated pointer waypoint emitted along a smooth pointerMove duration.
pub struct PointerWaypoint {
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub pressure: f64 = 0.0;
    pub tiltX: i32 = 0;
    pub tiltY: i32 = 0;
    pub twist: u16 = 0;
    pub elapsedMs: u64 = 0;
}

/// Linearly interpolate pointer coordinates from `(x0, y0)` to `(x1, y1)` across `steps` ticks.
pub fn interpolatePointerMove(
    alloc: std.mem.Allocator,
    x0: f64,
    y0: f64,
    x1: f64,
    y1: f64,
    durationMs: u64,
    stepIntervalMs: u64,
): ManagedVec<PointerWaypoint>! {
    let out = ManagedVec<PointerWaypoint>.init(alloc);
    errdefer out.deinit();

    if (durationMs == 0 || stepIntervalMs == 0 || durationMs <= stepIntervalMs) {
        try out.push(PointerWaypoint{ x: x1, y: y1, elapsedMs: durationMs });
        return out;
    }

    const totalSteps = (durationMs + stepIntervalMs - 1) / stepIntervalMs;
    let s: u64 = 1;
    while (s <= totalSteps) {
        const t = f64(s) / f64(totalSteps);
        const cx = x0 + (x1 - x0) * t;
        const cy = y0 + (y1 - y0) * t;
        const el = if (s == totalSteps) durationMs else s * stepIntervalMs;
        try out.push(PointerWaypoint{
            x: cx,
            y: cy,
            elapsedMs: el,
        });
        s += 1;
    }
    return out;
}

/// Validate target viewport coordinates against `(viewportWidth, viewportHeight)` (`MoveTargetOutOfBounds`).
pub fn validateViewportTarget(x: f64, y: f64, viewportWidth: f64, viewportHeight: f64): BidiException? {
    if (x < 0.0 || y < 0.0 || x > viewportWidth || y > viewportHeight) {
        return BidiException{
            errorCode: .MoveTargetOutOfBounds,
            message: "Move target coordinates are outside the viewport bounds",
        };
    }
    return null;
}

/// Active multi-touch pointer contact state.
pub struct TouchContact {
    pub pointerId: u32 = 0;
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub radiusX: f64 = 1.0;
    pub radiusY: f64 = 1.0;
    pub force: f64 = 0.5;
    pub active: bool = true;
}

/// Tracks simultaneous active touch points for multi-touch pinch/zoom/swipe gestures.
pub struct MultiTouchTracker {
    pub contacts: ManagedVec<TouchContact>;

    pub static fn init(): MultiTouchTracker {
        return MultiTouchTracker{ contacts: ManagedVec<TouchContact>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.contacts.deinit();
    }

    pub fn touchStart(*_, alloc: std.mem.Allocator, pointerId: u32, x: f64, y: f64, force: f64): void! {
        let i: usize = 0;
        while (i < _.contacts.items.len) {
            if (_.contacts.items[i].pointerId == pointerId) {
                _.contacts.items[i].x = x;
                _.contacts.items[i].y = y;
                _.contacts.items[i].force = force;
                _.contacts.items[i].active = true;
                return;
            }
            i += 1;
        }
        if (_.contacts.capacity() == 0) _.contacts.alloc = alloc;
        try _.contacts.push(TouchContact{
            pointerId: pointerId,
            x: x,
            y: y,
            force: force,
            active: true,
        });
    }

    pub fn touchMove(*_, pointerId: u32, x: f64, y: f64): bool {
        let i: usize = 0;
        while (i < _.contacts.items.len) {
            if (_.contacts.items[i].active && _.contacts.items[i].pointerId == pointerId) {
                _.contacts.items[i].x = x;
                _.contacts.items[i].y = y;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn touchEnd(*_, pointerId: u32): bool {
        let i: usize = 0;
        while (i < _.contacts.items.len) {
            if (_.contacts.items[i].active && _.contacts.items[i].pointerId == pointerId) {
                _.contacts.items[i].active = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn activeTouchCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.contacts.items.len) {
            if (_.contacts.items[i].active) cnt += 1;
            i += 1;
        }
        return cnt;
    }
}

/// Synchronized tick slice aggregating one step per source at tick index `tickIdx`.
pub struct TickSlice {
    pub tickIdx: usize = 0;
    pub durationMs: u64 = 0;
    pub steps: ManagedVec<InputActionStep> = ManagedVec<InputActionStep>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.steps.deinit();
    }
}

/// Per-source action sequence submitted to `input.performActions`.
pub struct SourceActionSequence {
    pub sourceId: string = "";
    pub sourceKind: InputSourceKind = InputSourceKind.Key;
    pub steps: ManagedVec<InputActionStep> = ManagedVec<InputActionStep>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.steps.deinit();
    }
}

/// Transpose per-source action sequences into synchronized tick slices (`ActionDispatcher.dispatchActions`).
/// Tick `t`'s duration is `max(step.durationMs)` across all sources active at tick `t`.
pub fn buildSynchronizedTicks(alloc: std.mem.Allocator, sequences: []const SourceActionSequence): ManagedVec<TickSlice>! {
    let ticks = ManagedVec<TickSlice>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < ticks.items.len) {
            ticks.items[k].deinit(alloc);
            k += 1;
        }
        ticks.deinit();
    }

    let maxLen: usize = 0;
    let si: usize = 0;
    while (si < sequences.len) {
        if (sequences[si].steps.items.len > maxLen) maxLen = sequences[si].steps.items.len;
        si += 1;
    }

    let t: usize = 0;
    while (t < maxLen) {
        let slice = TickSlice{ tickIdx: t, durationMs: 0, steps: ManagedVec<InputActionStep>.init(alloc) };
        errdefer slice.deinit(alloc);
        si = 0;
        while (si < sequences.len) {
            if (t < sequences[si].steps.items.len) {
                const st = sequences[si].steps.items[t];
                if (st.durationMs > slice.durationMs) slice.durationMs = st.durationMs;
                try slice.steps.push(st);
            }
            si += 1;
        }
        try ticks.push(slice);
        t += 1;
    }
    return ticks;
}

/// Check if an ASCII character requires the Shift modifier on a US keyboard (`keyUtils.js` `getIsShifted`).
pub fn requiresShiftOnUsLayout(ch: u8): bool {
    if (ch >= 'A' && ch <= 'Z') return true;
    return switch (ch) {
        '~', '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '{', '}', '|', ':', '"', '<', '>', '?' => true,
        else => false,
    };
}

/// Map a shifted US keyboard symbol back to its unshifted base key (`'!'` -> `'1'`).
pub fn unshiftedBaseKey(ch: u8): u8 {
    if (ch >= 'A' && ch <= 'Z') return ch + 32;
    return switch (ch) {
        '~' => '`', '!' => '1', '@' => '2', '#' => '3', '$' => '4', '%' => '5',
        '^' => '6', '&' => '7', '*' => '8', '(' => '9', ')' => '0', '_' => '-',
        '+' => '=', '{' => '[', '}' => ']', '|' => '\\', ':' => ';', '"' => '\'',
        '<' => ',', '>' => '.', '?' => '/',
        else => ch,
    };
}
