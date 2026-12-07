// Event emitters ported from utila/lib/{Emitter,LiteEmitter,PipingEmitter}.js
const std = @import("std");
import { JsonValue } from "cap:json";

pub const CtxPtr = (*anyopaque)?;
pub const ListenerFn = *const fn (JsonValue, CtxPtr) void;
pub const AnyListenerFn = *const fn (JsonValue, []const u8, CtxPtr) void;

pub struct ListenerEntry {
    event_name: []const u8 = "",
    callback: ListenerFn,
    ctx: CtxPtr = null,
    once_only: bool = false,
    fired: bool = false,
}

pub struct AnyListenerEntry {
    callback: AnyListenerFn,
    ctx: CtxPtr = null,
}

pub struct LiteEmitter {
    alloc: std.mem.Allocator,
    listeners: std.ArrayList(ListenerEntry) = .empty,

    pub static fn init(alloc: std.mem.Allocator): LiteEmitter {
        return LiteEmitter { alloc: alloc };
    }

    pub fn deinit(*_) {
        _.listeners.deinit(_.alloc);
    }

    pub fn on(*_, event_name: []const u8, cb: ListenerFn, ctx: CtxPtr): !*LiteEmitter {
        try _.listeners.append(_.alloc, ListenerEntry {
            event_name: event_name,
            callback: cb,
            ctx: ctx,
            once_only: false,
        });
        return _;
    }

    pub fn once(*_, event_name: []const u8, cb: ListenerFn, ctx: CtxPtr): !*LiteEmitter {
        try _.listeners.append(_.alloc, ListenerEntry {
            event_name: event_name,
            callback: cb,
            ctx: ctx,
            once_only: true,
        });
        return _;
    }

    pub fn off(*_, event_name: []const u8, cb: ListenerFn): *LiteEmitter {
        for (i of 0.._.listeners.items.len) {
            if (std.mem.eql(u8, _.listeners.items[i].event_name, event_name) && _.listeners.items[i].callback == cb) {
                * = _.listeners.orderedRemove(i);
                break;
            }
        }
        return _;
    }

    pub fn emit(*_, event_name: []const u8, data: JsonValue) {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (std.mem.eql(u8, _.listeners.items[i].event_name, event_name) && !_.listeners.items[i].fired) {
                const entry = _.listeners.items[i];
                if (entry.once_only) {
                    _.listeners.items[i].fired = true;
                }
                entry.callback(data, entry.ctx);
            }
            i += 1;
        }
        let j: usize = 0;
        while (j < _.listeners.items.len) {
            if (_.listeners.items[j].fired) {
                * = _.listeners.orderedRemove(j);
            } else {
                j += 1;
            }
        }
    }
}

pub struct Emitter {
    alloc: std.mem.Allocator,
    listeners: std.ArrayList(ListenerEntry) = .empty,
    any_listeners: std.ArrayList(AnyListenerEntry) = .empty,
    disabled_events: std.ArrayList([]const u8) = .empty,

    pub static fn init(alloc: std.mem.Allocator): Emitter {
        return Emitter { alloc: alloc };
    }

    pub fn deinit(*_) {
        _.listeners.deinit(_.alloc);
        _.any_listeners.deinit(_.alloc);
        _.disabled_events.deinit(_.alloc);
    }

    pub fn on(*_, event_name: []const u8, cb: ListenerFn, ctx: CtxPtr): !*Emitter {
        try _.listeners.append(_.alloc, ListenerEntry {
            event_name: event_name,
            callback: cb,
            ctx: ctx,
            once_only: false,
        });
        return _;
    }

    pub fn once(*_, event_name: []const u8, cb: ListenerFn, ctx: CtxPtr): !*Emitter {
        try _.listeners.append(_.alloc, ListenerEntry {
            event_name: event_name,
            callback: cb,
            ctx: ctx,
            once_only: true,
        });
        return _;
    }

    pub fn onAnyEvent(*_, cb: AnyListenerFn, ctx: CtxPtr): !*Emitter {
        try _.any_listeners.append(_.alloc, AnyListenerEntry { callback: cb, ctx: ctx });
        return _;
    }

    pub fn removeEvent(*_, event_name: []const u8, cb: ListenerFn): *Emitter {
        for (i of 0.._.listeners.items.len) {
            if (std.mem.eql(u8, _.listeners.items[i].event_name, event_name) && _.listeners.items[i].callback == cb) {
                * = _.listeners.orderedRemove(i);
                break;
            }
        }
        return _;
    }

    pub fn removeListeners(*_, event_name: []const u8): *Emitter {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (std.mem.eql(u8, _.listeners.items[i].event_name, event_name)) {
                * = _.listeners.orderedRemove(i);
            } else {
                i += 1;
            }
        }
        return _;
    }

    pub fn removeAllListeners(*_): *Emitter {
        _.listeners.clearRetainingCapacity();
        return _;
    }

    pub fn disableEmitter(*_, event_name: []const u8): !void {
        if (_.isDisabled(event_name)) return error.AlreadyDisabled;
        try _.disabled_events.append(_.alloc, event_name);
    }

    pub fn enableEmitter(*_, event_name: []const u8): !void {
        for (i of 0.._.disabled_events.items.len) {
            if (std.mem.eql(u8, _.disabled_events.items[i], event_name)) {
                * = _.disabled_events.orderedRemove(i);
                return;
            }
        }
        return error.NotDisabled;
    }

    pub fn isDisabled(event_name: []const u8): bool {
        for (name of _.disabled_events.items) {
            if (std.mem.eql(u8, name, event_name)) return true;
        }
        return false;
    }

    pub fn emit(*_, event_name: []const u8, data: JsonValue) {
        if (_.isDisabled(event_name)) return;
        for (any_entry of _.any_listeners.items) {
            any_entry.callback(data, event_name, any_entry.ctx);
        }
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (std.mem.eql(u8, _.listeners.items[i].event_name, event_name) && !_.listeners.items[i].fired) {
                const entry = _.listeners.items[i];
                if (entry.once_only) {
                    _.listeners.items[i].fired = true;
                }
                entry.callback(data, entry.ctx);
            }
            i += 1;
        }
        let j: usize = 0;
        while (j < _.listeners.items.len) {
            if (_.listeners.items[j].fired) {
                * = _.listeners.orderedRemove(j);
            } else {
                j += 1;
            }
        }
    }
}

pub struct PipingEmitter {
    alloc: std.mem.Allocator,
    base: Emitter,
    pipes: std.ArrayList(*PipingEmitter) = .empty,

    pub static fn init(alloc: std.mem.Allocator): PipingEmitter {
        return PipingEmitter {
            alloc: alloc,
            base: Emitter.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.base.deinit();
        _.pipes.deinit(_.alloc);
    }

    pub fn on(*_, event_name: []const u8, cb: ListenerFn, ctx: CtxPtr): !*PipingEmitter {
        * = try _.base.on(event_name, cb, ctx);
        return _;
    }

    pub fn once(*_, event_name: []const u8, cb: ListenerFn, ctx: CtxPtr): !*PipingEmitter {
        * = try _.base.once(event_name, cb, ctx);
        return _;
    }

    pub fn onAnyEvent(*_, cb: AnyListenerFn, ctx: CtxPtr): !*PipingEmitter {
        * = try _.base.onAnyEvent(cb, ctx);
        return _;
    }

    pub fn off(*_, event_name: []const u8, cb: ListenerFn): *PipingEmitter {
        * = _.base.removeEvent(event_name, cb);
        return _;
    }

    pub fn pipe(*_, target: *PipingEmitter): !*PipingEmitter {
        try _.pipes.append(_.alloc, target);
        return _;
    }

    pub fn unpipe(*_, target: *PipingEmitter): *PipingEmitter {
        for (i of 0.._.pipes.items.len) {
            if (_.pipes.items[i] == target) {
                * = _.pipes.orderedRemove(i);
                break;
            }
        }
        return _;
    }

    pub fn emit(*_, event_name: []const u8, data: JsonValue) {
        for (target of _.pipes.items) {
            target.emit(event_name, data);
        }
        _.base.emit(event_name, data);
    }
}
