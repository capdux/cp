const std = @import("std");
import { DOM_NONE } from "./dom";

pub const CLICK_TIMEOUT_MS: u64 = 500;
pub const CLICK_MAX_DIST_PX: f64 = 20.0;

pub const DOMEventKind = enum(u8) {
    keydown = 0,
    keypress = 1,
    beforeinput = 2,
    compositionstart = 3,
    compositionupdate = 4,
    compositionend = 5,
    mousedown = 6,
    mouseup = 7,
    click = 8,
    dblclick = 9,
    paste = 10,
    copy = 11,
    cut = 12,
    dragstart = 13,
    dragover = 14,
    drop = 15,
    focus = 16,
    blur = 17,
};

pub const DOMEvent = struct {
    pub kind: DOMEventKind,
    pub key: []const u8 = "",
    pub keyCode: u32 = 0,
    pub ctrlKey: bool = false,
    pub metaKey: bool = false,
    pub altKey: bool = false,
    pub shiftKey: bool = false,
    pub clientX: f64 = 0.0,
    pub clientY: f64 = 0.0,
    pub button: u8 = 0,
    pub text: []const u8 = "",
    pub html: []const u8 = "",
    pub inputType: []const u8 = "",
    pub targetDomId: u32 = DOM_NONE,
    pub timeStamp: u64 = 0,
    pub defaultPrevented: bool = false,

    pub fn preventDefault(*_) {
        _.defaultPrevented = true;
    }

    pub static fn keyDown(key: []const u8, keyCode: u32, timeMs: u64): DOMEvent {
        return DOMEvent{
            kind: .keydown,
            key: key,
            keyCode: keyCode,
            timeStamp: timeMs,
        };
    }

    pub static fn mouseDown(x: f64, y: f64, timeMs: u64): DOMEvent {
        return DOMEvent{
            kind: .mousedown,
            clientX: x,
            clientY: y,
            timeStamp: timeMs,
        };
    }

    pub static fn pasteEvent(text: []const u8, html: []const u8, timeMs: u64): DOMEvent {
        return DOMEvent{
            kind: .paste,
            text: text,
            html: html,
            timeStamp: timeMs,
        };
    }
};

pub const LastClick = struct {
    pub time: u64 = 0,
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub typeCount: u8 = 0,
};

pub const Dragging = struct {
    pub active: bool = false,
    pub from: usize = 0,
    pub to: usize = 0,
    pub isMove: bool = true,
    pub sliceText: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (t := _.sliceText) unsafe { alloc.free(t); }
        _.sliceText = null;
        _.active = false;
    }
};

pub const InputState = struct {
    pub shiftKey: bool = false,
    pub mouseDownActive: bool = false,
    pub lastKeyCode: u32 = 0,
    pub lastKeyCodeTime: u64 = 0,
    pub lastClick: LastClick = LastClick{},
    pub lastSelectionOrigin: []const u8 = "",
    pub lastSelectionTime: u64 = 0,
    pub lastIOSEnter: u64 = 0,
    pub lastFocus: u64 = 0,
    pub lastTouch: u64 = 0,
    pub composing: bool = false,
    pub compositionNodeId: u32 = DOM_NONE,
    pub compositionEndedAt: u64 = 0,
    pub compositionID: u32 = 1,
    pub compositionPendingChanges: usize = 0,
    pub domChangeCount: usize = 0,
    pub dragging: Dragging = Dragging{},
    pub shiftKeyPastePlain: bool = false,
    pub keydownCount: usize = 0,
    pub pasteCount: usize = 0,
    pub copyCount: usize = 0,
    pub cutCount: usize = 0,
    pub dropCount: usize = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.dragging.deinit(alloc);
    }

    /// Computes click multiplicity (1 = single, 2 = double, 3 = triple) based on
    /// elapsed time (< 500ms) and pointer distance (< 20px).
    pub fn recordClick(*_, x: f64, y: f64, nowMs: u64): u8 {
        const dx = x - _.lastClick.x;
        const dy = y - _.lastClick.y;
        const distSq = dx * dx + dy * dy;
        const withinDist = distSq < (CLICK_MAX_DIST_PX * CLICK_MAX_DIST_PX);
        const withinTime = nowMs >= _.lastClick.time && (nowMs - _.lastClick.time) < CLICK_TIMEOUT_MS;

        let nextType: u8 = 1;
        if (withinTime && withinDist) {
            nextType = if (_.lastClick.typeCount >= 3) 1 else _.lastClick.typeCount + 1;
        }
        _.lastClick = LastClick{
            time: nowMs,
            x: x,
            y: y,
            typeCount: nextType,
        };
        return nextType;
    }

    pub fn startComposition(*_, nodeId: u32) {
        _.composing = true;
        _.compositionNodeId = nodeId;
        _.compositionID += 1;
        _.compositionPendingChanges = 0;
    }

    pub fn updateComposition(*_) {
        if (_.composing) {
            _.compositionPendingChanges += 1;
        }
    }

    pub fn endComposition(*_, nowMs: u64) {
        _.composing = false;
        _.compositionNodeId = DOM_NONE;
        _.compositionEndedAt = nowMs;
        _.compositionPendingChanges = 0;
    }

    pub fn recentlyEndedComposition(nowMs: u64, windowMs: u64): bool {
        if (_.compositionEndedAt == 0 || nowMs < _.compositionEndedAt) return false;
        return (nowMs - _.compositionEndedAt) <= windowMs;
    }

    pub fn startDrag(*_, alloc: std.mem.Allocator, startPos: usize, to: usize, text: []const u8, isMove: bool): !void {
        _.dragging.deinit(alloc);
        _.dragging = Dragging{
            active: true,
            from: startPos,
            to: to,
            isMove: isMove,
            sliceText: try unsafe { alloc.dupe(u8, text) },
        };
    }

    pub fn clearDrag(*_, alloc: std.mem.Allocator) {
        _.dragging.deinit(alloc);
    }

    pub fn recordSelectionOrigin(*_, origin: []const u8, nowMs: u64) {
        _.lastSelectionOrigin = origin;
        _.lastSelectionTime = nowMs;
    }
};
