// packages/chromium-bidi/src/input_actions.cp
// Pure-CP port of `src/bidiMapper/modules/input/`:
// InputSource, InputState, InputStateManager, ActionDispatcher, and InputProcessor.

const std = @import("std");
import { lookupUsKey, modifierBitForKey, MOD_ALT, MOD_CTRL, MOD_META, MOD_SHIFT } from "./keyboard_us_layout.cp";

/// Input source type (`none` | `key` | `pointer` | `wheel`).
pub enum InputSourceKind {
    None = 0,
    Key = 1,
    Pointer = 2,
    Wheel = 3,
}

/// Pointer device subtype (`mouse` | `pen` | `touch`).
pub enum PointerSubType {
    Mouse = 0,
    Pen = 1,
    Touch = 2,
}

/// Coordinate origin for pointer/wheel actions (`viewport` | `pointer` | `element`).
pub enum ActionOriginKind {
    Viewport = 0,
    Pointer = 1,
    Element = 2,
}

/// Action step type executed inside a tick.
pub enum ActionStepKind {
    Pause = 0,
    KeyDown = 1,
    KeyUp = 2,
    PointerDown = 3,
    PointerUp = 4,
    PointerMove = 5,
    WheelScroll = 6,
}

/// Single input action step (`ActionDispatcher.js`).
pub struct InputActionStep {
    pub sourceId: string = "";
    pub sourceKind: InputSourceKind = InputSourceKind.Key;
    pub stepKind: ActionStepKind = ActionStepKind.Pause;
    pub keyValue: string = "";
    pub button: u8 = 0;
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub deltaX: f64 = 0.0;
    pub deltaY: f64 = 0.0;
    pub durationMs: u64 = 0;
    pub origin: ActionOriginKind = ActionOriginKind.Viewport;
}

/// Tracked state of a single input source (pressed keys / buttons / pointer coordinates).
pub struct InputSourceState {
    pub id: string = "";
    pub kind: InputSourceKind = InputSourceKind.Key;
    pub pointerType: PointerSubType = PointerSubType.Mouse;
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub pressedButtonsMask: u16 = 0;
    pub modifiersMask: u8 = 0;
    pub pressedKeys: std.ArrayListUnmanaged(string) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pressedKeys.deinit(alloc);
    }

    pub fn isKeyPressed(k: string): bool {
        let i: usize = 0;
        while (i < _.pressedKeys.items.len) {
            if (std.mem.eql(u8, _.pressedKeys.items[i], k)) return true;
            i += 1;
        }
        return false;
    }

    pub fn pressKey(*_, alloc: std.mem.Allocator, k: string): void! {
        if (!_.isKeyPressed(k)) {
            try _.pressedKeys.append(alloc, k);
        }
        _.modifiersMask |= modifierBitForKey(k);
    }

    pub fn releaseKey(*_, k: string) {
        let i: usize = 0;
        while (i < _.pressedKeys.items.len) {
            if (std.mem.eql(u8, _.pressedKeys.items[i], k)) {
                * = _.pressedKeys.orderedRemove(i);
                break;
            }
            i += 1;
        }
        _.modifiersMask &= ~modifierBitForKey(k);
    }

    pub fn pressButton(*_, button: u8) {
        if (button < 16) _.pressedButtonsMask |= (@as(u16, 1) << u4(button));
    }

    pub fn releaseButton(*_, button: u8) {
        if (button < 16) _.pressedButtonsMask &= ~(@as(u16, 1) << u4(button));
    }
}

/// Dispatched synthetic CDP input event recorded by `ActionDispatcher`.
pub struct DispatchedInputEvent {
    pub cdpMethod: string = ""; // "Input.dispatchKeyEvent" / "Input.dispatchMouseEvent"
    pub eventType: string = ""; // "keyDown" / "keyUp" / "mousePressed" / "mouseMoved" / "mouseWheel"
    pub key: string = "";
    pub code: string = "";
    pub keyCode: u32 = 0;
    pub modifiers: u8 = 0;
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub deltaX: f64 = 0.0;
    pub deltaY: f64 = 0.0;
    pub button: u8 = 0;
}

/// Per-context InputState & ActionDispatcher (`InputState.js` + `ActionDispatcher.js`).
pub struct InputActionDispatcher {
    pub contextId: string;
    pub sources: std.ArrayListUnmanaged(InputSourceState);
    pub dispatchedEvents: std.ArrayListUnmanaged(DispatchedInputEvent);
    pub totalTicks: u64;

    pub static fn init(contextId: string): InputActionDispatcher {
        return InputActionDispatcher{
            contextId: contextId,
            sources: .empty,
            dispatchedEvents: .empty,
            totalTicks: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.sources.items.len) {
            _.sources.items[i].deinit(alloc);
            i += 1;
        }
        _.sources.deinit(alloc);
        _.dispatchedEvents.deinit(alloc);
    }

    fn getOrCreateSource(*_, alloc: std.mem.Allocator, id: string, kind: InputSourceKind): usize! {
        let i: usize = 0;
        while (i < _.sources.items.len) {
            if (std.mem.eql(u8, _.sources.items[i].id, id)) return i;
            i += 1;
        }
        try _.sources.append(alloc, InputSourceState{ id: id, kind: kind });
        return _.sources.items.len - 1;
    }

    /// Execute a single action step and emit corresponding CDP input event(s).
    pub fn dispatchStep(*_, alloc: std.mem.Allocator, step: InputActionStep): void! {
        const idx = try _.getOrCreateSource(alloc, step.sourceId, step.sourceKind);
        _.totalTicks += 1;

        switch (step.stepKind) {
            ActionStepKind.Pause => {},
            ActionStepKind.KeyDown => {
                try _.sources.items[idx].pressKey(alloc, step.keyValue);
                const def = lookupUsKey(step.keyValue);
                let kStr = step.keyValue;
                let cStr: string = "";
                let kCode: u32 = 0;
                if (d := def) {
                    kStr = d.key;
                    cStr = d.code;
                    kCode = d.keyCode;
                }
                try _.dispatchedEvents.append(alloc, DispatchedInputEvent{
                    cdpMethod: "Input.dispatchKeyEvent",
                    eventType: "keyDown",
                    key: kStr,
                    code: cStr,
                    keyCode: kCode,
                    modifiers: _.sources.items[idx].modifiersMask,
                });
            },
            ActionStepKind.KeyUp => {
                _.sources.items[idx].releaseKey(step.keyValue);
                const def = lookupUsKey(step.keyValue);
                let kStr = step.keyValue;
                let cStr: string = "";
                let kCode: u32 = 0;
                if (d := def) {
                    kStr = d.key;
                    cStr = d.code;
                    kCode = d.keyCode;
                }
                try _.dispatchedEvents.append(alloc, DispatchedInputEvent{
                    cdpMethod: "Input.dispatchKeyEvent",
                    eventType: "keyUp",
                    key: kStr,
                    code: cStr,
                    keyCode: kCode,
                    modifiers: _.sources.items[idx].modifiersMask,
                });
            },
            ActionStepKind.PointerMove => {
                if (step.origin == ActionOriginKind.Pointer) {
                    _.sources.items[idx].x += step.x;
                    _.sources.items[idx].y += step.y;
                } else {
                    _.sources.items[idx].x = step.x;
                    _.sources.items[idx].y = step.y;
                }
                try _.dispatchedEvents.append(alloc, DispatchedInputEvent{
                    cdpMethod: "Input.dispatchMouseEvent",
                    eventType: "mouseMoved",
                    x: _.sources.items[idx].x,
                    y: _.sources.items[idx].y,
                    modifiers: _.sources.items[idx].modifiersMask,
                });
            },
            ActionStepKind.PointerDown => {
                _.sources.items[idx].pressButton(step.button);
                try _.dispatchedEvents.append(alloc, DispatchedInputEvent{
                    cdpMethod: "Input.dispatchMouseEvent",
                    eventType: "mousePressed",
                    x: _.sources.items[idx].x,
                    y: _.sources.items[idx].y,
                    button: step.button,
                    modifiers: _.sources.items[idx].modifiersMask,
                });
            },
            ActionStepKind.PointerUp => {
                _.sources.items[idx].releaseButton(step.button);
                try _.dispatchedEvents.append(alloc, DispatchedInputEvent{
                    cdpMethod: "Input.dispatchMouseEvent",
                    eventType: "mouseReleased",
                    x: _.sources.items[idx].x,
                    y: _.sources.items[idx].y,
                    button: step.button,
                    modifiers: _.sources.items[idx].modifiersMask,
                });
            },
            ActionStepKind.WheelScroll => {
                try _.dispatchedEvents.append(alloc, DispatchedInputEvent{
                    cdpMethod: "Input.dispatchMouseEvent",
                    eventType: "mouseWheel",
                    x: step.x,
                    y: step.y,
                    deltaX: step.deltaX,
                    deltaY: step.deltaY,
                });
            },
        }
    }

    /// Release all pressed keys and pointer buttons (`input.releaseActions`).
    pub fn releaseAll(*_, alloc: std.mem.Allocator): usize! {
        let released: usize = 0;
        let i: usize = 0;
        while (i < _.sources.items.len) {
            while (_.sources.items[i].pressedKeys.items.len > 0) {
                const k = _.sources.items[i].pressedKeys.pop().?;
                try _.dispatchedEvents.append(alloc, DispatchedInputEvent{
                    cdpMethod: "Input.dispatchKeyEvent",
                    eventType: "keyUp",
                    key: k,
                });
                released += 1;
            }
            _.sources.items[i].modifiersMask = 0;
            if (_.sources.items[i].pressedButtonsMask != 0) {
                _.sources.items[i].pressedButtonsMask = 0;
                try _.dispatchedEvents.append(alloc, DispatchedInputEvent{
                    cdpMethod: "Input.dispatchMouseEvent",
                    eventType: "mouseReleased",
                    x: _.sources.items[i].x,
                    y: _.sources.items[i].y,
                });
                released += 1;
            }
            i += 1;
        }
        return released;
    }
}
