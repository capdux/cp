// Cytoscape CyEventEmitter with namespaces, one-shot listeners, selector delegation, and dispatch
// Ported from cytoscape/src/emitter.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";
import { CytoscapeEvent, EventLog } from "./event.cp";
import { trimAscii, splitWhitespace } from "./util.cp";

pub type EventCallback = fn (ev: *CytoscapeEvent, ctx: usize);

pub struct ListenerEntry {
    pub id: u64 = 0,
    pub eventName: []u8 = "",
    pub namespace: []u8 = "",
    pub selector: []u8 = "",
    pub callback: EventCallback? = null,
    pub context: usize = 0,
    pub once: bool = false,
    pub firedCount: usize = 0,
    pub active: bool = true,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.eventName.len > 0) unsafe { allocator.free(_.eventName); }
        if (_.namespace.len > 0) unsafe { allocator.free(_.namespace); }
        if (_.selector.len > 0) unsafe { allocator.free(_.selector); }
        _.eventName = "";
        _.namespace = "";
        _.selector = "";
    }
}

pub struct ParsedEventSpec {
    pub eventName: []const u8,
    pub namespace: []const u8,
}

pub fn parseEventSpec(spec: []const u8): ParsedEventSpec {
    const trimmed = trimAscii(spec);
    if (dot := std.mem.indexOfScalar(u8, trimmed, '.')) {
        return ParsedEventSpec{
            eventName: trimmed[0..dot],
            namespace: trimmed[dot + 1..],
        };
    }
    return ParsedEventSpec{
        eventName: trimmed,
        namespace: "",
    };
}

pub struct CyEventEmitter {
    pub listeners: ManagedVec<ListenerEntry> = ManagedVec<ListenerEntry>.init(std.heap.page_allocator),
    pub nextListenerId: u64 = 1,
    pub recordEvents: bool = false,
    pub log: EventLog = EventLog.init(),

    pub static fn init(): CyEventEmitter {
        return CyEventEmitter{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            _.listeners.items[i].deinit(allocator);
            i += 1;
        }
        _.listeners.deinit();
        _.log.deinit(allocator);
    }

    pub fn on(
        *_,
        allocator: std.mem.Allocator,
        eventsStr: []const u8,
        selector: []const u8,
        callback: EventCallback?,
        context: usize,
    ): !u64 {
        return try _.addListenerInternal(allocator, eventsStr, selector, callback, context, false);
    }

    pub fn one(
        *_,
        allocator: std.mem.Allocator,
        eventsStr: []const u8,
        selector: []const u8,
        callback: EventCallback?,
        context: usize,
    ): !u64 {
        return try _.addListenerInternal(allocator, eventsStr, selector, callback, context, true);
    }

    fn addListenerInternal(
        *_,
        allocator: std.mem.Allocator,
        eventsStr: []const u8,
        selector: []const u8,
        callback: EventCallback?,
        context: usize,
        once: bool,
    ): !u64 {
        const specs = try splitWhitespace(allocator, eventsStr);
        defer { unsafe { allocator.free(specs); } }
        let firstId: u64 = 0;
        for (spec of specs) {
            const parsed = parseEventSpec(spec);
            if (parsed.eventName.len == 0 && parsed.namespace.len == 0) continue;
            const id = _.nextListenerId;
            _.nextListenerId += 1;
            if (firstId == 0) firstId = id;
            const en = try unsafe { allocator.dupe(u8, parsed.eventName) };
            errdefer { unsafe { allocator.free(en); } }
            const ns = try unsafe { allocator.dupe(u8, parsed.namespace) };
            errdefer { unsafe { allocator.free(ns); } }
            const sel = try unsafe { allocator.dupe(u8, trimAscii(selector)) };
            if (_.listeners.capacity() == 0) _.listeners.alloc = allocator;
            try _.listeners.push(ListenerEntry{
                id: id,
                eventName: en,
                namespace: ns,
                selector: sel,
                callback: callback,
                context: context,
                once: once,
                firedCount: 0,
                active: true,
            });
        }
        return firstId;
    }

    /// Remove listeners matching event spec (e.g. "tap", "tap.myns", ".myns", or "" for all).
    pub fn off(*_, allocator: std.mem.Allocator, eventsStr: []const u8, selector: []const u8): !usize {
        const trimmedEvents = trimAscii(eventsStr);
        const trimmedSel = trimAscii(selector);
        if (trimmedEvents.len == 0 && trimmedSel.len == 0) {
            const n = _.listeners.items.len;
            let i: usize = 0;
            while (i < _.listeners.items.len) {
                _.listeners.items[i].deinit(allocator);
                i += 1;
            }
            _.listeners.clearRetainingCapacity();
            return n;
        }

        const specs = try splitWhitespace(allocator, trimmedEvents);
        defer { unsafe { allocator.free(specs); } }

        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            let matched = false;
            if (specs.len == 0) {
                matched = trimmedSel.len == 0 || std.mem.eql(u8, _.listeners.items[i].selector, trimmedSel);
            } else {
                for (spec of specs) {
                    const parsed = parseEventSpec(spec);
                    const nameMatch = parsed.eventName.len == 0 || std.mem.eql(u8, _.listeners.items[i].eventName, parsed.eventName);
                    const nsMatch = parsed.namespace.len == 0 || std.mem.eql(u8, _.listeners.items[i].namespace, parsed.namespace);
                    const selMatch = trimmedSel.len == 0 || std.mem.eql(u8, _.listeners.items[i].selector, trimmedSel);
                    if (nameMatch && nsMatch && selMatch) {
                        matched = true;
                        break;
                    }
                }
            }
            if (matched) {
                _.listeners.items[i].deinit(allocator);
                * = _.listeners.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    pub fn removeById(*_, allocator: std.mem.Allocator, id: u64): bool {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (_.listeners.items[i].id == id) {
                _.listeners.items[i].deinit(allocator);
                * = _.listeners.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn removeAllListeners(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            _.listeners.items[i].deinit(allocator);
            i += 1;
        }
        _.listeners.clearRetainingCapacity();
    }

    /// Emit an event, invoking all matching active listeners and removing `once` listeners.
    pub fn emit(*_, allocator: std.mem.Allocator, ev: *CytoscapeEvent): !usize {
        if (_.recordEvents) {
            try _.log.push(allocator, ev.*);
        }
        let invoked: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (ev.isImmediatePropagationStopped()) break;
            let entry = &_.listeners.items[i];
            if (!entry.active) {
                i += 1;
                continue;
            }
            const nameMatch = entry.eventName.len == 0 || std.mem.eql(u8, entry.eventName, "*") || std.mem.eql(u8, entry.eventName, ev.typeName);
            const nsMatch = ev.namespace.len == 0 || entry.namespace.len == 0 || std.mem.eql(u8, entry.namespace, ev.namespace);
            if (nameMatch && nsMatch) {
                entry.firedCount += 1;
                invoked += 1;
                if (cb := entry.callback) {
                    cb(ev, entry.context);
                }
                if (entry.once) {
                    _.listeners.items[i].deinit(allocator);
                    * = _.listeners.orderedRemove(i);
                    continue;
                }
            }
            i += 1;
        }
        return invoked;
    }

    pub fn emitSimple(*_, allocator: std.mem.Allocator, eventSpec: []const u8): !usize {
        let ev = CytoscapeEvent.init(eventSpec);
        defer ev.deinit(allocator);
        return try _.emit(allocator, &ev);
    }

    pub fn listenerCount(eventName: []const u8): usize {
        if (eventName.len == 0) return _.listeners.items.len;
        const parsed = parseEventSpec(eventName);
        let count: usize = 0;
        for (entry of _.listeners.items) {
            const nameMatch = parsed.eventName.len == 0 || std.mem.eql(u8, entry.eventName, parsed.eventName);
            const nsMatch = parsed.namespace.len == 0 || std.mem.eql(u8, entry.namespace, parsed.namespace);
            if (nameMatch && nsMatch) count += 1;
        }
        return count;
    }
}
