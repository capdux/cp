// packages/chromium-bidi/src/session_manager.cp
// Pure-CP port of `src/bidiMapper/modules/session/`:
// SubscriptionManager, EventManager, SessionProcessor, and AclManager.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException, ErrorCode } from "./protocol_errors.cp";

/// Individual WebDriver BiDi event subscription (`session.subscribe`).
pub struct BidiSubscription {
    pub id: string = "";
    pub eventName: string = ""; // exact event or domain name (e.g. "network" or "network.responseCompleted")
    pub contextId: string = ""; // "" = global subscription
    pub userContextId: string = "";
    pub priority: u64 = 0;
    pub active: bool = true;
}

/// Manages global, context-scoped, and user-context-scoped BiDi event subscriptions (`SubscriptionManager.js`).
pub struct SubscriptionManager {
    pub subscriptions: ManagedVec<BidiSubscription>;
    pub nextPriority: u64;

    pub static fn init(): SubscriptionManager {
        return SubscriptionManager{
            subscriptions: ManagedVec<BidiSubscription>.init(std.heap.page_allocator),
            nextPriority: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.subscriptions.deinit();
    }

    /// Add a subscription for `eventName` (or domain wildcard) on optional `contextId` / `userContextId`.
    pub fn subscribe(
        *_,
        alloc: std.mem.Allocator,
        subId: string,
        eventName: string,
        contextId: string,
        userContextId: string,
    ): void! {
        const prio = _.nextPriority;
        _.nextPriority += 1;
        if (_.subscriptions.capacity() == 0) _.subscriptions.alloc = alloc;
        try _.subscriptions.push(BidiSubscription{
            id: subId,
            eventName: eventName,
            contextId: contextId,
            userContextId: userContextId,
            priority: prio,
            active: true,
        });
    }

    /// Unsubscribe by subscription ID (`session.unsubscribe` with `subscriptions: [...]`).
    pub fn unsubscribeById(*_, subId: string): bool {
        let i: usize = 0;
        while (i < _.subscriptions.items.len) {
            if (_.subscriptions.items[i].active && std.mem.eql(u8, _.subscriptions.items[i].id, subId)) {
                _.subscriptions.items[i].active = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Unsubscribe by `(eventName, contextId)` attribute pair.
    pub fn unsubscribeByAttributes(*_, eventName: string, contextId: string): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.subscriptions.items.len) {
            const s = _.subscriptions.items[i];
            if (s.active && std.mem.eql(u8, s.eventName, eventName) && std.mem.eql(u8, s.contextId, contextId)) {
                _.subscriptions.items[i].active = false;
                removed += 1;
            }
            i += 1;
        }
        return removed;
    }

    /// Check if `eventName` (e.g. `"network.beforeRequestSent"`) is subscribed for `(contextId, userContextId)`.
    pub fn isSubscribed(eventName: string, contextId: string, userContextId: string): bool {
        let i: usize = 0;
        while (i < _.subscriptions.items.len) {
            const s = _.subscriptions.items[i];
            if (!s.active) {
                i += 1;
                continue;
            }
            const nameMatch = matchesEventName(s.eventName, eventName);
            const ctxMatch = s.contextId.len == 0 || std.mem.eql(u8, s.contextId, contextId);
            const ucMatch = s.userContextId.len == 0 || std.mem.eql(u8, s.userContextId, userContextId);
            if (nameMatch && ctxMatch && ucMatch) return true;
            i += 1;
        }
        return false;
    }

    pub fn activeCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.subscriptions.items.len) {
            if (_.subscriptions.items[i].active) cnt += 1;
            i += 1;
        }
        return cnt;
    }
}

/// Check if subscription `pattern` matches concrete `eventName` (supports domain-level `"network"` matching `"network.*"`).
pub fn matchesEventName(pattern: string, eventName: string): bool {
    if (std.mem.eql(u8, pattern, eventName)) return true;
    if (std.mem.indexOfScalar(u8, pattern, '.') == null) {
        if (std.mem.startsWith(u8, eventName, pattern) &&
            eventName.len > pattern.len &&
            eventName[pattern.len] == '.') {
            return true;
        }
    }
    return false;
}

/// Buffered BiDi event entry (`EventManager.js`).
pub struct BufferedBidiEvent {
    pub eventName: string = "";
    pub contextId: string = "";
    pub userContextId: string = "";
    pub payloadJson: string = "{}";
    pub emitted: bool = false;
}

/// EventManager buffers events (e.g., `log.entryAdded`, `browsingContext.contextCreated`) and
/// dispatches them whenever matching subscriptions are active (`EventManager.js`).
pub struct EventManager {
    pub subscriptions: SubscriptionManager;
    pub buffer: ManagedVec<BufferedBidiEvent>;
    pub emittedEvents: ManagedVec<BufferedBidiEvent>;
    pub maxBufferSize: usize;

    pub static fn init(maxBufferSize: usize): EventManager {
        return EventManager{
            subscriptions: SubscriptionManager.init(),
            buffer: ManagedVec<BufferedBidiEvent>.init(std.heap.page_allocator),
            emittedEvents: ManagedVec<BufferedBidiEvent>.init(std.heap.page_allocator),
            maxBufferSize: if (maxBufferSize > 0) maxBufferSize else 100,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.subscriptions.deinit(alloc);
        _.buffer.deinit();
        _.emittedEvents.deinit();
    }

    /// Register an event; emit immediately if subscribed, otherwise buffer for replay upon future subscribe.
    pub fn registerEvent(
        *_,
        alloc: std.mem.Allocator,
        eventName: string,
        contextId: string,
        userContextId: string,
        payloadJson: string,
    ): bool! {
        if (_.subscriptions.isSubscribed(eventName, contextId, userContextId)) {
            if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
            try _.emittedEvents.push(BufferedBidiEvent{
                eventName: eventName,
                contextId: contextId,
                userContextId: userContextId,
                payloadJson: payloadJson,
                emitted: true,
            });
            return true;
        }
        if (_.buffer.items.len >= _.maxBufferSize) {
            * = _.buffer.orderedRemove(0);
        }
        if (_.buffer.capacity() == 0) _.buffer.alloc = alloc;
        try _.buffer.push(BufferedBidiEvent{
            eventName: eventName,
            contextId: contextId,
            userContextId: userContextId,
            payloadJson: payloadJson,
            emitted: false,
        });
        return false;
    }

    /// Subscribe and immediately replay any buffered matching events.
    pub fn subscribeAndReplay(
        *_,
        alloc: std.mem.Allocator,
        subId: string,
        eventName: string,
        contextId: string,
        userContextId: string,
    ): usize! {
        try _.subscriptions.subscribe(alloc, subId, eventName, contextId, userContextId);
        let replayed: usize = 0;
        let i: usize = 0;
        while (i < _.buffer.items.len) {
            const ev = _.buffer.items[i];
            if (!ev.emitted && _.subscriptions.isSubscribed(ev.eventName, ev.contextId, ev.userContextId)) {
                _.buffer.items[i].emitted = true;
                if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
                try _.emittedEvents.push(_.buffer.items[i]);
                replayed += 1;
            }
            i += 1;
        }
        return replayed;
    }
}

/// WebDriver BiDi `session.status` response (`SessionProcessor.js`).
pub struct SessionStatusResult {
    pub ready: bool = true;
    pub message: string = "already connected";
}

/// WebDriver BiDi Session state (`SessionProcessor.js`).
pub struct SessionProcessor {
    pub sessionId: string;
    pub acceptInsecureCerts: bool;
    pub browserName: string;
    pub browserVersion: string;
    pub platformName: string;
    pub active: bool;

    pub static fn init(sessionId: string): SessionProcessor {
        return SessionProcessor{
            sessionId: sessionId,
            acceptInsecureCerts: false,
            browserName: "chrome",
            browserVersion: "161.0.8208.0",
            platformName: "linux",
            active: true,
        };
    }

    pub fn status(): SessionStatusResult {
        return SessionStatusResult{
            ready: !_.active,
            message: if (_.active) "already connected" else "ready",
        };
    }

    pub fn endSession(*_) {
        _.active = false;
    }
}
