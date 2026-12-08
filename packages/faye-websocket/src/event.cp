import { bytesEq } from "cap:bin";
const std = @import("std");

pub const CAPTURING_PHASE: u8 = 1;
pub const AT_TARGET: u8 = 2;
pub const BUBBLING_PHASE: u8 = 3;

pub struct WsEvent {
    pub event_type: []const u8,
    pub bubbles: bool = false,
    pub cancelable: bool = false,
    pub event_phase: u8 = AT_TARGET,
    pub default_prevented: bool = false,
    pub propagation_stopped: bool = false,
    pub data: []const u8 = "",
    pub is_binary: bool = false,
    pub code: u16 = 0,
    pub reason: []const u8 = "",
    pub message: []const u8 = "",

    pub static fn init(event_type: []const u8): WsEvent {
        return WsEvent{ .event_type = event_type };
    }

    pub fn initEvent(*_, event_type: []const u8, can_bubble: bool, cancelable: bool) {
        _.event_type = event_type;
        _.bubbles = can_bubble;
        _.cancelable = cancelable;
    }

    pub fn stopPropagation(*_) { _.propagation_stopped = true; }
    pub fn preventDefault(*_) { if (_.cancelable) _.default_prevented = true; }
}

pub const EventHandlerFn = *const fn (ctx: ?*anyopaque, event: *const WsEvent) void;

pub struct EventListener {
    pub event_type: []const u8,
    pub handler: EventHandlerFn,
    pub ctx: *anyopaque? = null,
}

pub struct EventTarget {
    allocator: std.mem.Allocator,
    listeners: std.ArrayListUnmanaged(EventListener),
    pub onopen: EventHandlerFn? = null,
    pub onmessage: EventHandlerFn? = null,
    pub onerror: EventHandlerFn? = null,
    pub onclose: EventHandlerFn? = null,
    pub hook_ctx: *anyopaque? = null,

    pub static fn init(allocator: std.mem.Allocator): EventTarget {
        return EventTarget{ .allocator = allocator, .listeners = .empty };
    }

    pub fn deinit(*_) { _.listeners.deinit(_.allocator); }

    pub fn addEventListener(*_, event_type: []const u8, handler: EventHandlerFn, ctx: *anyopaque?): !void {
        try _.listeners.append(_.allocator, EventListener{ .event_type = event_type, .handler = handler, .ctx = ctx });
    }

    pub fn removeEventListener(*_, event_type: []const u8, handler: EventHandlerFn) {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            const l = _.listeners.items[i];
            if (bytesEq(l.event_type, event_type) and l.handler == handler) {
                * = _.listeners.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn dispatchEvent(*_, event: *WsEvent) {
        event.event_phase = AT_TARGET;
        if (bytesEq(event.event_type, "open")) {
            if (cb := _.onopen) cb(_.hook_ctx, event);
        } else if (bytesEq(event.event_type, "message")) {
            if (cb := _.onmessage) cb(_.hook_ctx, event);
        } else if (bytesEq(event.event_type, "error")) {
            if (cb := _.onerror) cb(_.hook_ctx, event);
        } else if (bytesEq(event.event_type, "close")) {
            if (cb := _.onclose) cb(_.hook_ctx, event);
        }
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            const l = _.listeners.items[i];
            if (bytesEq(l.event_type, event.event_type)) l.handler(l.ctx, event);
            i += 1;
        }
    }
}
